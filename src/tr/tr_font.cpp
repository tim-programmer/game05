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
                        std::exit(1);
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
        spdlog::critical("Expected format 4 for cmap table, got {}", format);
        std::exit(1);
    }

    return result;
}

namespace tr {

    glyph::glyph()
    {
    }

    font font::generate_sdf(std::string_view font_name, const std::vector<uint8_t>& font_data, int sdf_padding, int sdf_edge, float pixel_scale)
    {
        font fo;
        stbtt_fontinfo font_info;

        // check cache if font exists
        int error = stbtt_InitFont(&font_info, font_data.data(), stbtt_GetFontOffsetForIndex(font_data.data(), 0));
        if(error == 0) {
            spdlog::critical("Unable to initialise font engine for '{}'", font_name);
            std::exit(1);
        }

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

            // spdlog::debug("    Glyph: {}; Width: {}; Height: {}; xoffs: {}; yoffs: {}", n, gw, gh, xoffs, yoffs);

            glyph& g = fo.m_glyphs[n];
            g.m_index = n;
            g.m_glyph_width = gw;
            g.m_glyph_height = gh;
            g.m_xoffs = static_cast<float>(xoffs + sdf_padding);
            g.m_yoffs = static_cast<float>(yoffs + sdf_padding);
            g.m_padding = sdf_padding;

            int advance{ 0 };
            int left_side_bearing{ 0 };
            stbtt_GetGlyphHMetrics(&font_info, n, &advance, &left_side_bearing);
            g.m_advance_width = static_cast<float>(advance) * fo.m_scale;
            g.m_left_side_bearing = static_cast<float>(left_side_bearing) * fo.m_scale;

            // Note to future me the bounding box does not include the padding
            int bb_x0{ 0 }, bb_y0{ 0 }, bb_x1{ 0 }, bb_y1{ 0 };
            stbtt_GetGlyphBox(&font_info, n, &bb_x0, &bb_y0, &bb_x1, &bb_y1);
            g.m_bb_x0 = static_cast<float>(bb_x0) * fo.m_scale;
            g.m_bb_y0 = static_cast<float>(bb_y0) * fo.m_scale;
            g.m_bb_x1 = static_cast<float>(bb_x1) * fo.m_scale;
            g.m_bb_y1 = static_cast<float>(bb_y1) * fo.m_scale;

            // spdlog::debug("    Advance: {}; Left Side Bearing: {}", advance, left_side_bearing);

            stbrp_rect rect {
                .id = n,
                .w = static_cast<stbrp_coord>(g.m_glyph_width),
                .h = static_cast<stbrp_coord>(g.m_glyph_height),
                .x = 0,
                .y = 0,
                .was_packed = 0
            };            
            rects.emplace_back(rect);
            glyph_pixel_data[n].assign(glyph_data, glyph_data + g.m_glyph_width * g.m_glyph_height);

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
            std::exit(1);
        }

        fo.m_surface_n = surface_n;

        spdlog::debug("Packed {} glyphs into {}x{} surface", rects.size(), surface_n, surface_n);

        fo.m_bits_per_pixel = 8;
        fo.m_pixel_data.resize(surface_n * surface_n * fo.m_bits_per_pixel / sizeof(uint8_t));

        // Pack glyph data into the pixel buffer
        for(auto& r : rects) {

            glyph& g = fo.m_glyphs[r.id];
            g.m_x1 = static_cast<float>(r.x) / static_cast<float>(surface_n);
            g.m_y1 = static_cast<float>(r.y) / static_cast<float>(surface_n);
            g.m_x2 = static_cast<float>(r.w + r.x - 1) / static_cast<float>(surface_n);
            g.m_y2 = static_cast<float>(r.h + r.y - 1) / static_cast<float>(surface_n);

            if(fo.m_texture_inverted) {
                std::swap(g.m_y1, g.m_y2);
            }

            // spdlog::debug("    Glyph: {} at {},{} {}x{}; TexCoords: {}, {}, {}, {}", r.id, r.x, r.y, r.w, r.h, g.m_x1 * surface_n, g.m_y1 * surface_n, g.m_x2 * surface_n, g.m_y2 * surface_n);

            const int max_y = r.h;
            const int max_x = r.w;

            for(int y = 0; y != max_y; ++y) {
                for(int x = 0; x != max_x; ++x) {
                    const int sx = r.x + x;
                    const int sy = r.y + y;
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

    std::optional<glyph> font::codepoint_to_glyph(uint32_t codepoint)
    {
        auto it = m_cp_to_glyph_index.find(codepoint);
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
        auto font_data{ tr::resource::load_binary(input_file) };
        font fo = generate_sdf(tr::resource::get_stem(input_file), font_data, sdf_padding, sdf_edge, pixel_scale);
        // debug writing out of the generated pixels to check for validity.
        stbi_write_png(std::string(output_file).c_str(), fo.m_surface_n, fo.m_surface_n, 1, fo.m_pixel_data.data(), fo.m_surface_n * fo.m_bits_per_pixel / 8);
        // Next we write out a json file with the font metrics and glyph positions.
        nlohmann::json j;
        j["ascent"] = fo.m_ascent;
        j["descent"] = fo.m_descent;
        j["line_gap"] = fo.m_line_gap;
        j["is_kerned"] = fo.m_is_kerned;
        j["scale"] = fo.m_scale;
        j["surface_n"] = fo.m_surface_n;
        j["bits_per_pixel"] = fo.m_bits_per_pixel;
        j["glyphs"] = nlohmann::json::array();
        for(const auto& [index, g] : fo.m_glyphs) {
            nlohmann::json jg;
            jg["index"] = g.m_index;
            jg["xoffs"] = g.m_xoffs;
            jg["yoffs"] = g.m_yoffs;
            jg["width"] = g.m_glyph_width;
            jg["height"] = g.m_glyph_height;
            jg["advance"] = g.m_advance_width;
            jg["left_side_bearing"] = g.m_left_side_bearing;
            jg["x1"] = g.m_x1;
            jg["y1"] = g.m_y1;
            jg["x2"] = g.m_x2;
            jg["y2"] = g.m_y2;
            jg["padding"] = g.m_padding;
            jg["bb_x0"] = g.m_bb_x0;
            jg["bb_y0"] = g.m_bb_y0;
            jg["bb_x1"] = g.m_bb_x1;
            jg["bb_y1"] = g.m_bb_y1;
            j["glyphs"].emplace_back(jg);
        }
        // Add the kerning table
        if(fo.m_is_kerned) {
            j["kerning"] = nlohmann::json::array();
            for(const auto& [glyph_pair, adjust] : fo.m_kerning) {
                nlohmann::json jk;
                jk["left_glyph"] = glyph_pair.first;
                jk["right_glyph"] = glyph_pair.second;
                jk["adjust"] = adjust;
                j["kerning"].emplace_back(jk);
            }
        }
        // Add the codepoint to glyph index map
        j["codepoint_to_glyph_index"] = nlohmann::json::array();
        for(const auto& [cp, gi] : fo.m_cp_to_glyph_index) {
            nlohmann::json jcg;
            jcg["codepoint"] = cp;
            jcg["glyph_index"] = gi;
            j["codepoint_to_glyph_index"].emplace_back(jcg);
        }
        // Write out the json file
        std::string ostem{ tr::resource::get_stem(output_file) };
        std::ofstream ofs(ostem + ".json");
        ofs << j.dump(4);
        ofs.close();    
    }

    font font::load(pipeline_factory& engine, std::string_view filename, int sdf_padding, int sdf_edge, float pixel_scale)
    {
        auto font_data = tr::resource::load_binary(filename);
        font fo = generate_sdf(tr::resource::get_stem(filename), font_data, sdf_padding, sdf_edge, pixel_scale);
        // Generate the texture
        fo.m_tex_ptr = engine.create_texture_from_memory(fo.m_pixel_data, fo.m_surface_n, fo.m_surface_n, 1, data_format::UINT8); // tr::data_format::R8 is more accurate
        stbi_write_png("last_font.png", fo.m_surface_n, fo.m_surface_n, 1, fo.m_pixel_data.data(), fo.m_surface_n * fo.m_bits_per_pixel / 8);
        // We can release the pixel data now the texture is created.
        fo.m_pixel_data.clear();
        fo.m_pixel_data.shrink_to_fit();
        return fo;
    }

    font::font()
    {
    }

    void font::draw(sprite_batcher_2d& renderer, int x, int y, float size, uint32_t c)
    {
        (void) x; (void) y; (void) c; (void) size;
        glm::vec2 pos{};
        glm::vec2 dim{};
        glm::vec4 tex{};
        renderer.push(pos, dim, tex, m_color);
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

        if(m_debug_trigger) {
            spdlog::debug("**** Scale: {}; size: {}, font_height: {}; ascent: {}; descent: {}; line_gap: {}", m_scale, size, m_font_height, m_ascent, m_descent, m_line_gap);
        }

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
            } else if(cp == ' ' || cp == 0x2003 /* em space */ || cp == 0x2002 /* en space */ || cp == 0x00A0 /* non-breaking space */) {
                // handle spaces
                // XXX em space should be a space of the font height in pixels. more or less.
                // XXX en space should be half an em space
                x += m_space_advance * size;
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

            // Compute position and texture coordinates
            glm::vec4 pos{ x + g.m_bb_x0 * size, y - g.m_bb_y1 * size, x + g.m_bb_x1 * size, y - g.m_bb_y0 * size };
            glm::vec4 tex{ g.m_x1, g.m_y1, g.m_x2, g.m_y2 };
            renderer.push(pos, tex, m_color);

            // spdlog::debug("Codepoint: {}; Glyph: {}; TexCoords: {}, {}, {}, {}", cp, glyph_index, g.m_x1 * m_surface_n, g.m_y1 * m_surface_n, g.m_x2 * m_surface_n, g.m_y2 * m_surface_n);
            if(m_debug_trigger) {
                //spdlog::debug("Codepoint: {}; pos: {}, {}; dim: {}, {}; advance(scaled): {}; xoffs: {}; yoffs: {}", static_cast<char>(cp), pos.x, pos.y, dim.x, dim.y, g.m_advance_width * size, g.m_xoffs, g.m_yoffs);
                spdlog::debug("Codepoint: {}; Codepoint: {}, GlyphIndex: {}; x: {}, xoffs: {}, y:{}; yoffs: {}; left_side_bearing: {}; bb_x0: {}; bb_x1: {}; bb_y0: {}; bb_y1: {}; advance: {}", 
                    static_cast<char>(cp), 
                    static_cast<uint32_t>(cp), 
                    glyph_index, 
                    x, 
                    g.m_xoffs, 
                    y, 
                    g.m_yoffs, 
                    g.m_left_side_bearing * size, 
                    g.m_bb_x0 * size, 
                    g.m_bb_x1 * size, 
                    g.m_bb_y0 * size, 
                    g.m_bb_y1 * size,
                    g.m_advance_width * size);
                spdlog::debug("    pos: {}, {}; {}, {}", pos.x, pos.y, pos.w, pos.z);
            }

            last_index = glyph_index;

            x += g.m_advance_width * size;
        }

        if(m_debug_trigger) {
            m_debug_trigger = false;
        }
    }

}
