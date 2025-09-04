#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>

#include <nlohmann/json.hpp>
#include <glm/glm.hpp>

#include "tr_pipeline_factory.h"
#include "tr_render.h"

namespace tr {

    class glyph
    {
    public:
        glyph();

        friend class font;
    private:
        // the glyph index within the font
        int m_index{ 0 };
        float m_xoffs{ 0 };
        float m_yoffs{ 0 };
        int m_glyph_width{ 0 };
        int m_glyph_height{ 0 };
        float m_advance_width{ 0 };
        float m_left_side_bearing{ 0 };
        // position within the texture
        float m_x1{ 0 };
        float m_y1{ 0 };
        float m_x2{ 0 };
        float m_y2{ 0 };
        int m_padding{ 0 };
        float m_bb_x0{ 0 };
        float m_bb_y0{ 0 };
        float m_bb_x1{ 0 };
        float m_bb_y1{ 0 };
    };

    class font
    {
    public:
        font();
        
        void draw(sprite_batcher_2d& batch, int x, int y, float size, uint32_t c);
        // N.B. x,y are positions along the baseline.
        void draw(sprite_batcher_2d& batch, int x, int y, float size, std::string_view str_utf8);

        static font load(pipeline_factory& engine, std::string_view filename, int sdf_padding = 5, int sdf_edge = 128, float pixel_scale = 25.6f);
        static void generate_sdf_image(std::string_view input_file, std::string_view output_file, int sdf_padding, int sdf_edge, float pixel_scale);

        texture_object_ptr texture() const { return m_tex_ptr; }

        void trigger_debug() { m_debug_trigger = true; }
    private:
        static font generate_sdf(std::string_view font_name, const std::vector<uint8_t>& font_data, int sdf_padding, int sdf_edge, float pixel_scale);
        std::optional<glyph> codepoint_to_glyph(uint32_t codepoint);

        // what is more efficient here. A map of codepoint to glyph indicies and a map of glyph indicies to glyphs
        // or a single map of codepoints to glyphs, with the caveat that some glyphs may be mapped to by multiple codepoints?
        std::unordered_map<char32_t, int> m_cp_to_glyph_index;  // map from unicode codepoint to glyph index
        std::unordered_map<int, glyph> m_glyphs;                // map from glyph index to glyph
        float m_scale{ 0 };
        float m_ascent{ 0 };
        float m_descent{ 0 };
        float m_line_gap{ 0 };
        float m_font_height{ 0 };
        bool m_is_kerned{ false };
        // map from (left_glyph, right_glyph) to kerning adjustment
        std::map<std::pair<int, int>, float> m_kerning;
        texture_object_ptr m_tex_ptr{ nullptr };
        std::vector<uint8_t> m_pixel_data;
        int m_surface_n{ 0 };
        int m_bits_per_pixel{ 8 };
        glm::u8vec4 m_color{ 255, 255, 255, 255 };
        bool m_texture_inverted{ true };
        // cache advance width of space character.
        float m_space_advance{ 0 };
        // How many spaces per tab
        float m_spaces_per_tab{ 4.0f };

        bool m_debug_trigger{ true };
    };

}