#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>

#include <nlohmann/json.hpp>
#include <glm/glm.hpp>

#include "tr_pipeline_factory.h"
#include "tr_render.h"

namespace tr {

    struct glyph
    {
        /// the glyph index within the font
        int m_index{ 0 };
        /// Amount to move the position forward by when rendering
        float m_advance_width{ 0 };
        /// left position within the texture
        float m_x1{ 0 };
        /// top position within the texture
        float m_y1{ 0 };
        /// right position within the texture
        float m_x2{ 0 };
        /// bottom position within the texture
        float m_y2{ 0 };
        // bounding box, including padding.
        glm::vec4 m_position{ 0 };
    };

    class font
    {
    public:
        font() = default;
        
        void draw(sprite_batcher_2d& batch, int x, int y, float size, uint32_t c, glm::u8vec4 color);
        // N.B. x,y are positions along the baseline.
        void draw(sprite_batcher_2d& batch, int x, int y, float size, std::string_view str_utf8);

        // Load a font from a given ttf/otf file and return the font object.
        static font load(pipeline_factory& engine, std::string_view filename, int sdf_padding = 5, int sdf_edge = 128, float pixel_scale = 25.6f);
        // Load a font from a image file and json description. This is a more efficient way to load a font, but requires
        // pre-generation of the font image and json data.
        static font load(pipeline_factory& engine, std::string_view img_filename, std::string_view json_filename);
        static void generate_sdf_image(std::string_view input_file, std::string_view output_file, int sdf_padding, int sdf_edge, float pixel_scale);

        texture_object_ptr texture() const { return m_tex_ptr; }
        float font_height() const { return m_font_height; }
        std::optional<glyph> get_glyph(uint32_t cp) const;
        float pixel_scale() const { return m_pixel_scale; }
    private:
        static font generate_sdf(std::string_view font_name, const std::vector<uint8_t>& font_data, int sdf_padding, int sdf_edge, float pixel_scale);
        //std::optional<glyph> codepoint_to_glyph(uint32_t codepoint) const;
        void deserialize(const nlohmann::json& json);
        void serialize(nlohmann::json& json) const;

        // what is more efficient here. A map of codepoint to glyph indicies and a map of glyph indicies to glyphs
        // or a single map of codepoints to glyphs, with the caveat that some glyphs may be mapped to by multiple codepoints?
        std::unordered_map<char32_t, int> m_cp_to_glyph_index;  // map from unicode codepoint to glyph index
        std::unordered_map<int, glyph> m_glyphs;                // map from glyph index to glyph
        int m_padding{ 0 };
        float m_scale{ 0 };
        float m_ascent{ 0 };
        float m_descent{ 0 };
        float m_line_gap{ 0 };
        float m_font_height{ 0 };
        bool m_is_kerned{ false };
        int m_surface_n{ 0 };
        int m_bits_per_pixel{ 8 };
        float m_pixel_scale{ 0 };
        // cache advance width of space character.
        float m_space_advance{ 0 };
        // How many spaces per tab
        float m_spaces_per_tab{ 4.0f };
        // map from (left_glyph, right_glyph) to kerning adjustment
        std::map<std::pair<int, int>, float> m_kerning;
        texture_object_ptr m_tex_ptr{ nullptr };
        std::vector<uint8_t> m_pixel_data;
        bool m_texture_inverted{ true };
        glm::u8vec4 m_color{ 255, 255, 255, 255 };
    };

}