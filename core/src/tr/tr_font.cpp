#include <fstream>
#include <optional>
#include <spdlog/spdlog.h>

#include "tr_font.h"
#include "resource.h"

#include "utf8_decode.h"

#define STB_RECT_PACK_IMPLEMENTATION
#include "stb_rect_pack.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"


std::unordered_map<char32_t, int> map_index_to_codepoints(const stbtt_fontinfo& info)
{
    std::unordered_map<char32_t, int> result;

    stbtt_uint8 *data = info.data;
    stbtt_uint32 index_map = info.index_map;

    stbtt_uint16 format = ttUSHORT(data + index_map + 0);
    if (format == 4) {
        stbtt_uint16 segCount = ttUSHORT(data + index_map + 6) >> 1;
        stbtt_uint8 *endCount = data + index_map + 14;
        stbtt_uint8 *startCount = endCount + 2 + segCount * 2;
        stbtt_uint8 *idDelta = startCount + segCount * 2;
        stbtt_uint8 *idRangeOffset = idDelta + segCount * 2;
        
        //spdlog::debug("segCount: {}", segCount);
        for(char32_t n = 0; n != segCount; ++n) {
            const stbtt_uint16 end_code = ttUSHORT(endCount + n * 2);
            const stbtt_uint16 start_code = ttUSHORT(startCount + n * 2);
            const stbtt_int16 delta = ttSHORT(idDelta + n * 2);
            const stbtt_uint16 range_offset = ttUSHORT(idRangeOffset + n * 2);
            // spdlog::debug("  Segment {}: {}-{}, delta {}, range_offset {}", static_cast<uint32_t>(n), start_code, end_code, delta, range_offset);
            for(int cp = static_cast<int>(start_code); cp != static_cast<int>(end_code) + 1; ++cp) {
                int glyph_index = 0;
                if(range_offset == 0) {
                    glyph_index = (cp + delta) & 0xFFFF;
                } else {
                    const int idx = range_offset/2 + (cp - start_code);
                    if(idx < 0) {
                        spdlog::critical("Invalid index calculation");
                        throw std::runtime_error("");
                    }
                    const stbtt_uint16 glyph_id = ttUSHORT(idRangeOffset + n * 2 + idx * 2);
                    if(glyph_id == 0) {
                        glyph_index = 0;
                    } else {
                        glyph_index = (glyph_id + delta) & 0xFFFF;
                    }
                }
                // spdlog::debug("    Codepoint {} -> Glyph {}", cp, glyph_index);
                result[cp] = glyph_index;
            }
        }
    } else if(format == 12 || format == 13) {
        stbtt_uint32 ngroups = ttULONG(data+index_map+12);
        // Linear search the right group.
        for (stbtt_uint32 i = 0; i < ngroups; ++i) {
            stbtt_uint32 start = ttULONG(data + index_map + 16 + i*12);
            stbtt_uint32 end = ttULONG(data + index_map + 16 + i*12 + 4);
            stbtt_uint32 glyph_code = ttULONG(data + index_map + 16 + i*12 + 8);
            for(stbtt_uint32 cp = start; cp <= end; ++cp) {
                const int glyph_index = (format == 12) ? glyph_code + (cp - start) : glyph_code;
                result[cp] = glyph_index;
            }
        }
    } else {
        spdlog::critical("Expected format 4, 12 or 13 for cmap table, got {}", format);
        throw std::runtime_error("");
    }

    return result;
}

namespace tr {
    font font::generate_sdf(std::string_view font_name, const std::vector<uint8_t>& font_data, int sdf_padding, int sdf_edge, float pixel_scale)
    {
        font fo;
        stbtt_fontinfo font_info;

        // check cache if font exists
        int error = stbtt_InitFont(&font_info, font_data.data(), stbtt_GetFontOffsetForIndex(font_data.data(), 0));
        if(error == 0) {
            spdlog::critical("Unable to initialise font engine for '{}'", font_name);
            throw std::runtime_error("");
        }

        fo.m_pixel_scale = pixel_scale;

        spdlog::debug("Font loaded: {}; Padding: {}; Edginess: {}, Pixel Scale: {}", font_name, sdf_padding, sdf_edge, pixel_scale);

        int ascent{ 0 };
        int descent{ 0 };
        int line_gap{ 0 };
        stbtt_GetFontVMetrics(&font_info, &ascent, &descent, &line_gap);
        const int font_height = ascent - descent;
        fo.m_font_height = static_cast<float>(font_height) / pixel_scale;
        fo.m_ascent = static_cast<float>(ascent) / fo.m_font_height;
        fo.m_descent = static_cast<float>(descent) / fo.m_font_height;
        fo.m_line_gap = static_cast<float>(line_gap) / fo.m_font_height;

        fo.m_scale = stbtt_ScaleForPixelHeight(&font_info, pixel_scale);
        fo.m_padding = sdf_padding;

        fo.m_is_kerned = font_info.kern ? true : false;
        spdlog::debug("    Kerning: {}; Glyph Count: {}, Font Height: {}; Ascent: {}, Descent: {}, Line Gap: {}; Scale: {}", fo.m_is_kerned, font_info.numGlyphs, font_height, ascent, descent, line_gap, fo.m_scale );

        {
            stbtt_uint8 *data = font_info.data;
            const stbtt_uint32 index_map = font_info.index_map;
            const stbtt_uint16 format = ttUSHORT(data + index_map + 0);
            spdlog::debug("    cmap format: {}", format);
        }

        fo.m_cp_to_glyph_index = map_index_to_codepoints(font_info);
        spdlog::debug("    Codepoints mapped: {}", fo.m_cp_to_glyph_index.size());
        // for(const auto& [cp, gi] : fo.m_cp_to_glyph_index) {
        //     spdlog::debug("      Codepoint {} -> Glyph {}", static_cast<uint32_t>(cp), gi);
        // }

        // Storage for the packing rects.
        std::vector<stbrp_rect> rects;
        rects.reserve(font_info.numGlyphs);

        // glyph index/packing rect id to pixel data, used to copy into the final surface.
        std::unordered_map<int, std::vector<uint8_t>> glyph_pixel_data;
        glyph_pixel_data.reserve(font_info.numGlyphs);

        for(int n = 0; n != font_info.numGlyphs; ++n) {
            int gw{ 0 };
            int gh{ 0 };
            // N.B. to future me xoffs and yoffs *include* the padding
            int xoffs{ 0 };
            int yoffs{ 0 };

            uint8_t* glyph_data = stbtt_GetGlyphSDF(&font_info, 
                fo.m_scale, 
                n, 
                sdf_padding, 
                sdf_edge, 
                pixel_scale, 
                &gw, 
                &gh, 
                &xoffs, 
                &yoffs);
               
            if(glyph_data == nullptr) {
                // empty glyph
                // spdlog::debug("Skipped zero glyph data {}", n);
                continue;
            }

            if(gw == 0 || gh == 0) {
                // empty glyph
                // spdlog::debug("Skipped no width/height glyph {}", n);
                continue;
            }

            glyph& g = fo.m_glyphs[n];
            g.m_index = n;

            int advance{ 0 };
            stbtt_GetGlyphHMetrics(&font_info, n, &advance, nullptr);
            g.m_advance_width = static_cast<float>(advance) * fo.m_scale;

            // Note to future me the bounding box does not include the padding
            int bb_x0{ 0 }, bb_y0{ 0 }, bb_x1{ 0 }, bb_y1{ 0 };
            stbtt_GetGlyphBox(&font_info, n, &bb_x0, &bb_y0, &bb_x1, &bb_y1);
            // convert to scaled bounding box co-ordinates
            const float sbb_x0 = static_cast<float>(bb_x0) * fo.m_scale - sdf_padding;
            const float sbb_y1 = static_cast<float>(bb_y0) * fo.m_scale - sdf_padding;
            const float sbb_x1 = static_cast<float>(bb_x1) * fo.m_scale + sdf_padding;
            const float sbb_y0 = static_cast<float>(bb_y1) * fo.m_scale + sdf_padding;
            g.m_position = glm::vec4{ sbb_x0, -sbb_y0, sbb_x1, -sbb_y1 };

            stbrp_rect rect {
                .id = n,
                .w = static_cast<stbrp_coord>(gw + sdf_padding * 2),
                .h = static_cast<stbrp_coord>(gh + sdf_padding * 2),
                .x = 0,
                .y = 0,
                .was_packed = 0
            };            
            rects.emplace_back(rect);
            glyph_pixel_data[n].assign(glyph_data, glyph_data + gw * gh);

            STBTT_free(glyph_data, font_info.userdata);
        }

        bool packing_successful{ false };
        int surface_n{ 0 };
        for(surface_n = 128; surface_n != 8192 && !packing_successful; surface_n += 128) {
            stbrp_context pack_context;
            memset(&pack_context, 0, sizeof(pack_context));
            const int num_nodes = surface_n; // this is what the docs recommend
            std::vector<stbrp_node> nodes(num_nodes);
            stbrp_init_target(&pack_context, surface_n, surface_n, nodes.data(), num_nodes);
            stbrp_setup_heuristic(&pack_context, STBRP_HEURISTIC_Skyline_BL_sortHeight);
            stbrp_pack_rects(&pack_context, rects.data(), rects.size());
            bool packing_succeeded{ true };
            for(auto& r : rects) {
                if(!r.was_packed) {
                    packing_succeeded = false;
                    break;
                }
            }
            if(packing_succeeded) {
                packing_successful = true;
            } else {
                spdlog::info("Failed packing at {}x{}", surface_n, surface_n);
            }
        }

        if(!packing_successful) {
            spdlog::critical("Unable to pack all glyphs into {}x{} surface", surface_n, surface_n);
            throw std::runtime_error("");
        }

        fo.m_surface_n = surface_n;

        spdlog::debug("Packed {} glyphs into {}x{} surface", rects.size(), surface_n, surface_n);

        fo.m_bits_per_pixel = 8;
        fo.m_pixel_data.resize(surface_n * surface_n * fo.m_bits_per_pixel / sizeof(uint8_t));

        // Pack glyph data into the pixel buffer
        for(auto& r : rects) {

            glyph& g = fo.m_glyphs[r.id];
            g.m_tex_coords.x = static_cast<float>(r.x) / static_cast<float>(surface_n);
            g.m_tex_coords.y = static_cast<float>(r.y) / static_cast<float>(surface_n);
            g.m_tex_coords.z = static_cast<float>(r.w + r.x - 1) / static_cast<float>(surface_n);
            g.m_tex_coords.w = static_cast<float>(r.h + r.y - 1) / static_cast<float>(surface_n);

            if(fo.m_texture_inverted) {
                std::swap(g.m_tex_coords.y, g.m_tex_coords.w);
            }

            // spdlog::debug("    Glyph: {} at {},{} {}x{}; TexCoords: {}, {}, {}, {}", r.id, r.x, r.y, r.w, r.h, g.m_x1 * surface_n, g.m_y1 * surface_n, g.m_x2 * surface_n, g.m_y2 * surface_n);

            const int max_y = r.h - sdf_padding * 2;
            const int max_x = r.w - sdf_padding * 2;

            for(int y = 0; y != max_y; ++y) {
                for(int x = 0; x != max_x; ++x) {
                    const int sx = r.x + x + sdf_padding;
                    const int sy = r.y + y + sdf_padding;
                    fo.m_pixel_data[sy * surface_n + sx] = glyph_pixel_data[r.id][y * max_x + x];
                }
            }
        }

        if(fo.m_is_kerned) {
            const int kerning_table_length = stbtt_GetKerningTableLength(&font_info);
            spdlog::debug("Kerning table length: {}", kerning_table_length);
            if(kerning_table_length > 0) {
                std::vector<stbtt_kerningentry> kernings(kerning_table_length);
                stbtt_GetKerningTable(&font_info, kernings.data(), kerning_table_length);
                
                for(const auto& [left_glyph, right_glyph, advance] : kernings) {
                    //spdlog::debug("  {} {} {}", left_glyph, right_glyph, advance);
                    fo.m_kerning[{ left_glyph, right_glyph }] = static_cast<float>(advance) * fo.m_scale;
                }
            }
        }

        // Cache any frequently used metrics.
        // starting with the space character.
        int space_advance = 0;
        stbtt_GetCodepointHMetrics(&font_info, 0x20, &space_advance, nullptr);
        if(space_advance != 0) {
            fo.m_space_advance = space_advance * fo.m_scale;
        } else {
            fo.m_space_advance = 4.0f * fo.m_scale;
        }

        return fo;
    }

    std::optional<glyph> font::get_glyph(uint32_t cp) const
    {
        auto it = m_cp_to_glyph_index.find(cp);
        if(it != m_cp_to_glyph_index.end()) {
            auto g_it = m_glyphs.find(it->second);
            if(g_it != m_glyphs.end()) {
                return g_it->second;
            }
        }
        return std::nullopt;
    }

    void font::generate_sdf_image(std::string_view input_file, std::string_view output_file, int sdf_padding, int sdf_edge, float pixel_scale)
    {
        auto font_data{ resource::load_binary(input_file) };
        font fo = generate_sdf(resource::get_stem(input_file), font_data, sdf_padding, sdf_edge, pixel_scale);
        // debug writing out of the generated pixels to check for validity.
        stbi_write_png(std::string(output_file).c_str(), fo.m_surface_n, fo.m_surface_n, 1, fo.m_pixel_data.data(), fo.m_surface_n * fo.m_bits_per_pixel / 8);
        // Next we write out a json file with the font metrics and glyph positions.
        nlohmann::json j;
        fo.serialize(j);
        resource::write_json(resource::parent_path_and_stem(output_file) + ".json", j, true);
    }

    font font::load(pipeline_factory& engine, std::string_view filename, int sdf_padding, int sdf_edge, float pixel_scale)
    {
        auto font_data = resource::load_binary(filename);
        font fo = generate_sdf(resource::get_stem(filename), font_data, sdf_padding, sdf_edge, pixel_scale);
        // Generate the texture
        fo.m_tex_ptr = engine.create_texture_from_memory(fo.m_pixel_data, fo.m_surface_n, fo.m_surface_n, 1, data_format::UINT8); // tr::data_format::R8 is more accurate
        stbi_write_png("last_font.png", fo.m_surface_n, fo.m_surface_n, 1, fo.m_pixel_data.data(), fo.m_surface_n * fo.m_bits_per_pixel / 8);
        // We can release the pixel data now the texture is created.
        fo.m_pixel_data.clear();
        fo.m_pixel_data.shrink_to_fit();
        return fo;
    }

    void font::serialize(nlohmann::json& j) const
    {
        j["pixel_scale"] = m_pixel_scale;
        j["padding"] = m_padding;
        j["scale"] = m_scale;
        j["ascent"] = m_ascent;
        j["descent"] = m_descent;
        j["line_gap"] = m_line_gap;
        j["font_height"] = m_font_height;
        j["is_kerned"] = m_is_kerned;
        j["surface_n"] = m_surface_n;
        j["bits_per_pixel"] = m_bits_per_pixel;
        j["space_advance"] = m_space_advance;
        j["spaces_per_tab"] = m_spaces_per_tab;
        j["glyphs"] = nlohmann::json::array();
        for(const auto& [index, g] : m_glyphs) {
            nlohmann::json jg;
            jg["index"] = g.m_index;
            jg["advance"] = g.m_advance_width;
            jg["x1"] = g.m_tex_coords.x;
            jg["y1"] = g.m_tex_coords.y;
            jg["x2"] = g.m_tex_coords.z;
            jg["y2"] = g.m_tex_coords.w;
            jg["bb_x0"] = g.m_position.x;
            jg["bb_y0"] = g.m_position.y;
            jg["bb_x1"] = g.m_position.z;
            jg["bb_y1"] = g.m_position.w;
            j["glyphs"].emplace_back(jg);
        }
        // Add the kerning table
        if(m_is_kerned) {
            j["kerning"] = nlohmann::json::array();
            for(const auto& [glyph_pair, adjust] : m_kerning) {
                nlohmann::json jk;
                jk["left_glyph"] = glyph_pair.first;
                jk["right_glyph"] = glyph_pair.second;
                jk["adjust"] = adjust;
                j["kerning"].emplace_back(jk);
            }
        }
        // Add the codepoint to glyph index map
        j["codepoint_to_glyph_index"] = nlohmann::json::array();
        for(const auto& [cp, gi] : m_cp_to_glyph_index) {
            nlohmann::json jcg;
            jcg["codepoint"] = cp;
            jcg["glyph_index"] = gi;
            j["codepoint_to_glyph_index"].emplace_back(jcg);
        }
    }

    void font::deserialize(const nlohmann::json& json)
    {
        m_pixel_scale = json["pixel_scale"];
        m_padding = json["padding"];
        m_scale = json["scale"];
        m_ascent = json["ascent"];
        m_descent = json["descent"];
        m_line_gap = json["line_gap"];
        m_font_height = json["font_height"];
        m_is_kerned = json["is_kerned"];
        m_surface_n = json["surface_n"];
        m_bits_per_pixel = json["bits_per_pixel"];
        m_space_advance = json["space_advance"];
        m_spaces_per_tab = json["spaces_per_tab"];
        for(const auto& jg : json["glyphs"]) {
            glyph g;
            g.m_index = jg["index"];
            g.m_advance_width = jg["advance"];
            g.m_tex_coords.x = jg["x1"];
            g.m_tex_coords.y = jg["y1"];
            g.m_tex_coords.z = jg["x2"];
            g.m_tex_coords.w = jg["y2"];
            g.m_position.x = jg["bb_x0"];
            g.m_position.y = jg["bb_y0"];
            g.m_position.z = jg["bb_x1"];
            g.m_position.w = jg["bb_y1"];
            m_glyphs[g.m_index] = g;
        }
        if(m_is_kerned) {
            for(const auto& jk : json["kerning"]) {
                m_kerning[{jk["left_glyph"], jk["right_glyph"]}] = jk["adjust"];
            }
        }
        for(const auto& jcg : json["codepoint_to_glyph_index"]) {
            m_cp_to_glyph_index[jcg["codepoint"]] = jcg["glyph_index"];
        }
    }

    font font::load(pipeline_factory& engine, std::string_view img_filename, std::string_view json_filename)
    {
        font fo;
        fo.deserialize(resource::load_json(json_filename));
        // Generate the texture
        fo.m_tex_ptr = engine.create_texture(img_filename, false);
        return fo;
    }

    void font::draw(sprite_batcher_2d& renderer, int baseline_x, int baseline_y, float size, uint32_t cp, glm::u8vec4 color)
    {
        auto it = m_cp_to_glyph_index.find(cp);
        if(it == m_cp_to_glyph_index.end()) {
            spdlog::critical("Unable to map codepoint {}", cp);
            throw std::runtime_error("");
        }
        const int glyph_index = it->second;
        if(m_glyphs.find(glyph_index) == m_glyphs.end()) {
            spdlog::critical("Unable to find glyph {}", cp);
            throw std::runtime_error("");
        } 
        const glyph& g = m_glyphs.at(glyph_index);

        glm::vec4 baseline{ baseline_x, baseline_y, baseline_x, baseline_y };
        renderer.push((baseline + g.m_position) * size, g.m_tex_coords, color);
    }

    /**
     * @brief Draw a string of text at the given position using the given font at the given size.
     * The text is drawn from the baseline, with the x-coordinate being the left side of the text.
     * The y-coordinate is the top of the text, i.e. the position of the baseline.
     * The size is the size of the text in pixels, and is used to scale the text.
     * The string is given as a UTF-8 encoded string.
     * The function will handle line breaks, tabs, and spaces, but will not handle any other control characters.
     * The function will also handle kerning if the font has a kerning table.
     */
    void font::draw(sprite_batcher_2d& renderer, int baseline_x, int baseline_y, float size, std::string_view str_utf8)
    {
        float x = static_cast<float>(baseline_x);
        float y = static_cast<float>(baseline_y);

        auto codepoints = utf8_to_cp(str_utf8);
        int last_index = -1;
        for(auto cp : codepoints) {

            if(cp == '\n') {
                // handle line breaks
                x = static_cast<float>(baseline_x);
                y += (m_ascent + m_line_gap - m_descent) * size;
                last_index = -1;
                continue;
            } else if(cp == '\r') {
                // ignore carriage returns
                continue;
            } else if(cp == ' ' || cp == 0x00A0) {
                // handle spaces, both standard and non-breaking.
                x += m_space_advance * size;
                last_index = -1;
                continue;
            } else if(cp == 0x2003) {
                // em space - should be the font height
                x += m_font_height * size;
                last_index = -1;
                continue;
            } else if(cp == 0x2002) {
                // en space should be half an em space
                x += m_font_height * size / 2.0f;
                last_index = -1;
                continue;
            } else if(cp == '\t') {
                // handle tabs
                x += m_spaces_per_tab * m_space_advance * size;
                last_index = -1;
                continue;
            }

            auto it = m_cp_to_glyph_index.find(cp);
            if(it == m_cp_to_glyph_index.end()) {
                // should we draw a missing glyph symbol here?
                continue;
            }
            const int glyph_index = it->second;
            if(m_glyphs.find(glyph_index) == m_glyphs.end()) {
                // should we draw a missing glyph symbol here?
                continue;
            } 
            const glyph& g = m_glyphs.at(glyph_index);

            // Apply kerning
            if(m_is_kerned && last_index != -1) {
                auto k_it = m_kerning.find({ last_index, glyph_index });
                if(k_it != m_kerning.end()) {
                    const float adjust = static_cast<float>(k_it->second) * size;
                    x += adjust;
                }
            }

            glm::vec4 baseline{ x, y, x, y };
            renderer.push(baseline + g.m_position * size, g.m_tex_coords, m_color);

            last_index = glyph_index;

            x += g.m_advance_width * size;
        }
    }

}
