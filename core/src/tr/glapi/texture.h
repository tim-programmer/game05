#pragma once

#include <array>
#include <vector>
#include <string>
#include <memory>

#include <spdlog/spdlog.h>
#include <glad/gl.h>
#include <glm/glm.hpp>

#include "tr_texture.h"

#include "core_util.h"

namespace tr::gl {
    namespace {
        GLenum gl_transform_swizzle(texture::swizzles swizzle)
        {
            switch(swizzle)
            {
                case texture::swizzles::red:     return GL_RED;
                case texture::swizzles::green:   return GL_GREEN;
                case texture::swizzles::blue:    return GL_BLUE;
                case texture::swizzles::alpha:   return GL_ALPHA;
                case texture::swizzles::zero:    return GL_ZERO;
                case texture::swizzles::one:     return GL_ONE;
                default:
                    log_throw("Unrecognised swizzle given {}.", static_cast<int>(swizzle));
                break;
            }
        }

        GLenum gl_transform_wrap(texture::wrap_param wrap)
        {
            switch(wrap)
            {
                case texture::wrap_param::clamp_to_edge:
                    return GL_CLAMP_TO_EDGE;
                case texture::wrap_param::clamp_to_border:
                    return GL_CLAMP_TO_BORDER;
                case texture::wrap_param::mirror_clamp_to_edge:
                    return GL_MIRROR_CLAMP_TO_EDGE;
                case texture::wrap_param::repeat:
                    return GL_REPEAT;
                case texture::wrap_param::mirrored_repeat:
                    return GL_MIRRORED_REPEAT;
                case texture::wrap_param::MAX:
                default:
                    log_throw("Unrecognmised texture wrapping parameter {}", static_cast<int>(wrap));
            }
        }

        GLenum gl_transform_minmag_filter(texture::minmag_param mfilter)
        {
            switch(mfilter)
            {
                case texture::minmag_param::nearest:
                    return GL_NEAREST;
                case texture::minmag_param::linear:
                    return GL_LINEAR;
                case texture::minmag_param::nearest_mipmap_nearest:
                    return GL_NEAREST_MIPMAP_NEAREST;
                case texture::minmag_param::nearest_mipmap_linear:
                    return GL_NEAREST_MIPMAP_LINEAR;
                case texture::minmag_param::linear_mipmap_linear:
                    return GL_LINEAR_MIPMAP_LINEAR;
                case texture::minmag_param::MAX:
                default:
                    log_throw("Unrecognmised texture min/mag filter parameter {}", static_cast<int>(mfilter));
            }
        }

    }

    struct texture_impl final : public texture_object::impl
    {
        std::vector<unsigned> m_id_list{ };
        std::vector<unsigned> m_bindpoints{ };
        int m_width{ 0 };
        int m_height{ 0 };
        GLenum m_format{ GL_INVALID_ENUM };
        bool m_force_update{ true };

        std::array<texture::swizzles, 4> m_swizzles{ 
            texture::swizzles::red,
            texture::swizzles::green,
            texture::swizzles::blue,
            texture::swizzles::alpha,
        };
        float m_lod_bias{ 0.0f };
        texture::minmag_param m_min_filter{ texture::minmag_param::nearest };
        texture::minmag_param m_mag_filter{ texture::minmag_param::nearest };
        texture::wrap_param m_s_wrap{ texture::wrap_param::repeat };
        texture::wrap_param m_t_wrap{ texture::wrap_param::repeat };
        texture::wrap_param m_r_wrap{ texture::wrap_param::repeat };
        bool m_generate_mipmaps{ false };
        std::array<float,4> m_border_color{ 0, 0, 0, 0 };

        texture_impl() {}

        virtual ~texture_impl()
        {
            destroy();
        }

        GLenum convert_channels(size_t channels) const 
        {
            return channels == 1 ? GL_RED : channels == 3 ? GL_RGB : channels == 4 ? GL_RGBA : GL_INVALID_ENUM;
        }

        bool create(const nlohmann::json& cfg, size_t width, size_t height, size_t channels, void* img_data) override
        {
            if(!cfg.is_object()) {
                log_throw("Invalid texture configuration format.");
            }

            m_width = width;
            m_height = height;
            if((m_format = convert_channels(channels)) == GL_INVALID_ENUM) {
                log_throw("Failed to create empty opengl texture.");
            }

            unsigned int texture = 0;
            glGenTextures(1, &texture);
            m_id_list.emplace_back(texture);
            m_bindpoints.emplace_back(0);
            glBindTexture(GL_TEXTURE_2D, texture);

            if(cfg.contains("wrap-s") && cfg["wrap-s"].is_string()) {
                std::string wrap_s = cfg["wrap-s"].get<std::string>();
                set_wrap_from_string(GL_TEXTURE_WRAP_S, wrap_s, m_s_wrap);
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            }
            if(cfg.contains("wrap-t") && cfg["wrap-t"].is_string()) {
                std::string wrap_t = cfg["wrap-t"].get<std::string>();
                set_wrap_from_string(GL_TEXTURE_WRAP_T, wrap_t, m_t_wrap);
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            }
            if(cfg.contains("wrap-r") && cfg["wrap-r"].is_string()) {
                std::string wrap_r = cfg["wrap-r"].get<std::string>();
                set_wrap_from_string(GL_TEXTURE_WRAP_R, wrap_r, m_r_wrap);
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_R, GL_REPEAT);
            }

            if(cfg.contains("min-filter") && cfg["min-filter"].is_string()) {
                std::string min_filter = cfg["min-filter"].get<std::string>();
                if(min_filter == "nearest") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                    m_min_filter = texture::minmag_param::nearest;
                } else if(min_filter == "linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    m_min_filter = texture::minmag_param::linear;
                } else if(min_filter == "nearest-mipmap-nearest") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
                    m_min_filter = texture::minmag_param::nearest_mipmap_nearest;
                } else if(min_filter == "nearest-mipmap-linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
                    m_min_filter = texture::minmag_param::nearest_mipmap_linear;
                } else if(min_filter == "linear-mipmap-linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                    m_min_filter = texture::minmag_param::linear_mipmap_linear;
                } else {
                    log_throw("Unrecognized texture min filter string '{}'", min_filter);
                }
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            }

            if(cfg.contains("mag-filter") && cfg["mag-filter"].is_string()) {
                std::string mag_filter = cfg["mag-filter"].get<std::string>();
                if(mag_filter == "nearest") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                    m_mag_filter = texture::minmag_param::nearest;
                } else if(mag_filter == "linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    m_mag_filter = texture::minmag_param::linear;
                } else {
                    log_throw("Unrecognized texture mag filter string '{}'", mag_filter);
                }
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            }

            if(cfg.contains("lod-bias") && cfg["lod-bias"].is_number_float()) {
                m_lod_bias = cfg["lod-bias"].get<float>();
                glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, m_lod_bias);
            }

            if(cfg.contains("border-color") && cfg["border-color"].is_array() && cfg["border-color"].size() == 4) {
                m_border_color = {
                    cfg["border-color"][0].get<float>(),
                    cfg["border-color"][1].get<float>(),
                    cfg["border-color"][2].get<float>(),
                    cfg["border-color"][3].get<float>()
                };
                glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, m_border_color.data());
            }

            if(cfg.contains("swizzle") && cfg["swizzle"].is_string()) {
                auto swizzle_str = cfg["swizzle"].get<std::string>();
                if(swizzle_str.size() > 0) {
                    m_swizzles[0] = set_swizzle_from_char(swizzle_str[0]);
                }
                if(swizzle_str.size() > 1) {
                    m_swizzles[1] = set_swizzle_from_char(swizzle_str[1]);
                }
                if(swizzle_str.size() > 2) {
                    m_swizzles[2] = set_swizzle_from_char(swizzle_str[2]);
                }
                if(swizzle_str.size() > 3) {
                    m_swizzles[3] = set_swizzle_from_char(swizzle_str[3]);
                }

                setSwizzle(m_swizzles[0], m_swizzles[1], m_swizzles[2], m_swizzles[3]);
            }

            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            // N.B. We might want to consider using a different internal image format based on platform.
            // GL_COMPRESSED_RGBA etrc
            glTexImage2D(GL_TEXTURE_2D, 0, m_format, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, m_format, GL_UNSIGNED_BYTE, img_data);
            m_force_update = false;

            if(cfg.value("generate_mipmaps", false)) {
                glGenerateMipmap(GL_TEXTURE_2D);
                m_generate_mipmaps = true;
            }

            return true;
        }

        bool create(const toml::value& cfg, size_t width, size_t height, size_t channels, void* img_data) override
        {
            if(!cfg.is_table()) {
                log_throw("Invalid texture configuration format.");
            }

            m_width = width;
            m_height = height;
            if((m_format = convert_channels(channels)) == GL_INVALID_ENUM) {
                log_throw("Failed to create empty opengl texture.");
            }

            unsigned int texture = 0;
            glGenTextures(1, &texture);
            m_id_list.emplace_back(texture);
            m_bindpoints.emplace_back(0);
            glBindTexture(GL_TEXTURE_2D, texture);

            if(cfg.contains("wrap-s") && cfg.at("wrap-s").is_string()) {
                std::string wrap_s = cfg.at("wrap-s").as_string();
                set_wrap_from_string(GL_TEXTURE_WRAP_S, wrap_s, m_s_wrap);
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            }
            if(cfg.contains("wrap-t") && cfg.at("wrap-t").is_string()) {
                std::string wrap_t = cfg.at("wrap-t").as_string();
                set_wrap_from_string(GL_TEXTURE_WRAP_T, wrap_t, m_t_wrap);
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            }
            if(cfg.contains("wrap-r") && cfg.at("wrap-r").is_string()) {
                std::string wrap_r = cfg.at("wrap-r").as_string();
                set_wrap_from_string(GL_TEXTURE_WRAP_R, wrap_r, m_r_wrap);
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_R, GL_REPEAT);
            }

            if(cfg.contains("min-filter") && cfg.at("min-filter").is_string()) {
                std::string min_filter = cfg.at("min-filter").as_string();
                if(min_filter == "nearest") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                    m_min_filter = texture::minmag_param::nearest;
                } else if(min_filter == "linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    m_min_filter = texture::minmag_param::linear;
                } else if(min_filter == "nearest-mipmap-nearest") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
                    m_min_filter = texture::minmag_param::nearest_mipmap_nearest;
                } else if(min_filter == "nearest-mipmap-linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
                    m_min_filter = texture::minmag_param::nearest_mipmap_linear;
                } else if(min_filter == "linear-mipmap-linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                    m_min_filter = texture::minmag_param::linear_mipmap_linear;
                } else {
                    log_throw("Unrecognized texture min filter string '{}'", min_filter);
                }
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            }

            if(cfg.contains("mag-filter") && cfg.at("mag-filter").is_string()) {
                std::string mag_filter = cfg.at("mag-filter").as_string();
                if(mag_filter == "nearest") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                    m_mag_filter = texture::minmag_param::nearest;
                } else if(mag_filter == "linear") {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    m_mag_filter = texture::minmag_param::linear;
                } else {
                    log_throw("Unrecognized texture mag filter string '{}'", mag_filter);
                }
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            }

            if(cfg.contains("lod-bias") && cfg.at("lod-bias").is_floating()) {
                m_lod_bias = cfg.at("lod-bias").as_floating();
                glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, m_lod_bias);
            }

            if(cfg.contains("border-color") && cfg.at("border-color").is_array() && cfg.at("border-color").size() == 4) {
                m_border_color = toml::find<std::array<float,4>>(cfg, "border-color");
                glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, m_border_color.data());
            }

            if(cfg.contains("swizzle") && cfg.at("swizzle").is_string()) {
                auto swizzle_str = cfg.at("swizzle").as_string();
                if(swizzle_str.size() > 0) {
                    m_swizzles[0] = set_swizzle_from_char(swizzle_str[0]);
                }
                if(swizzle_str.size() > 1) {
                    m_swizzles[1] = set_swizzle_from_char(swizzle_str[1]);
                }
                if(swizzle_str.size() > 2) {
                    m_swizzles[2] = set_swizzle_from_char(swizzle_str[2]);
                }
                if(swizzle_str.size() > 3) {
                    m_swizzles[3] = set_swizzle_from_char(swizzle_str[3]);
                }

                setSwizzle(m_swizzles[0], m_swizzles[1], m_swizzles[2], m_swizzles[3]);
            }

            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            // N.B. We might want to consider using a different internal image format based on platform.
            // GL_COMPRESSED_RGBA etrc
            glTexImage2D(GL_TEXTURE_2D, 0, m_format, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, m_format, GL_UNSIGNED_BYTE, img_data);
            m_force_update = false;

            if(cfg.contains("generate_mipmaps") && cfg.at("generate_mipmaps").as_boolean()) {
                glGenerateMipmap(GL_TEXTURE_2D);
                m_generate_mipmaps = true;
            }

            return true;
        }

        texture::swizzles set_swizzle_from_char(char c)
        {
            texture::swizzles value;
            switch(c) {
                case 'r': value = texture::swizzles::red; break;
                case 'g': value = texture::swizzles::green; break;
                case 'b': value = texture::swizzles::blue; break;
                case 'a': value = texture::swizzles::alpha; break;
                case '0': value = texture::swizzles::zero; break;
                case '1': value = texture::swizzles::one; break;
                default:
                    log_throw("Invalid swizzle character '{}'", c);
            }
            return value;
        }

        void set_wrap_from_string(GLenum wrap_mode, const std::string& wrap, texture::wrap_param& wparam)
        {
            if(wrap == "clamp-to-edge") {
                glTexParameteri(GL_TEXTURE_2D, wrap_mode, GL_CLAMP_TO_EDGE);
                wparam = texture::wrap_param::clamp_to_edge;
            } else if(wrap == "clamp-to-border") {
                glTexParameteri(GL_TEXTURE_2D, wrap_mode, GL_CLAMP_TO_BORDER);
                wparam = texture::wrap_param::clamp_to_border;
            } else if(wrap == "mirror-clamp-to-edge") {
                glTexParameteri(GL_TEXTURE_2D, wrap_mode, GL_MIRROR_CLAMP_TO_EDGE);
                wparam = texture::wrap_param::mirror_clamp_to_edge;
            } else if(wrap == "repeat") {
                glTexParameteri(GL_TEXTURE_2D, wrap_mode, GL_REPEAT);
                wparam = texture::wrap_param::repeat;
            } else if(wrap == "mirrored-repeat") {
                glTexParameteri(GL_TEXTURE_2D, wrap_mode, GL_MIRRORED_REPEAT);
                wparam = texture::wrap_param::mirrored_repeat;
            } else {
                log_throw("Unrecognized texture wrap mode string '{}'", wrap);
            }
        }

        std::string wrap_as_string(texture::wrap_param wparam) const
        {
            switch(wparam) {
                case texture::wrap_param::clamp_to_edge: return "clamp-to-edge";
                case texture::wrap_param::clamp_to_border: return "clamp-to-border";
                case texture::wrap_param::mirror_clamp_to_edge: return "mirror-clamp-to-edge";
                case texture::wrap_param::repeat: return "repeat";
                case texture::wrap_param::mirrored_repeat: return "mirrored-repeat";
                default:
                    log_throw("Unrecognized texture wrap mode {}", static_cast<int>(wparam));
            }
        }

        std::string swizzle_as_string(texture::swizzles swizz) const
        {
            switch(swizz) {
                case texture::swizzles::red: return "r";
                case texture::swizzles::green: return "g";
                case texture::swizzles::blue: return "b";
                case texture::swizzles::alpha: return "a";
                case texture::swizzles::zero: return "0";
                case texture::swizzles::one: return "1";
                default:
                    log_throw("Unrecognized swizzle value {}", static_cast<int>(swizz));
            }
        }

        std::string minmag_as_string(texture::minmag_param mparam) const
        {
            switch(mparam) {
                case texture::minmag_param::nearest: return "nearest";
                case texture::minmag_param::linear: return "linear";
                case texture::minmag_param::nearest_mipmap_nearest: return "nearest-mipmap-nearest";
                case texture::minmag_param::nearest_mipmap_linear: return "nearest-mipmap-linear";
                case texture::minmag_param::linear_mipmap_linear: return "linear-mipmap-linear";
                default:
                    log_throw("Unrecognized minification/magnification value {}", static_cast<int>(mparam));
            }
        }

        bool create(size_t width, size_t height, size_t channels, tr::data_format dfmt) override
        {
            m_width = width;
            m_height = height;
            m_format = convert_channels(channels);
            if(m_format == GL_INVALID_ENUM) {
                log_throw("Failed to create empty opengl texture.");
            }

            unsigned int texture = 0;
            glGenTextures(1, &texture);
            m_id_list.emplace_back(texture);
            m_bindpoints.emplace_back(0);
            glBindTexture(GL_TEXTURE_2D, texture);
            // set the texture wrapping/filtering options (on the currently bound texture object)
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);	
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

            if(dfmt == tr::data_format::ARGB) {
                setSwizzle(texture::swizzles::blue, 
                    texture::swizzles::green, 
                    texture::swizzles::red,
                    texture::swizzles::alpha
                );
            }

            return true;
        }

        bool load(const void* img_data, size_t width, size_t height, size_t channels, tr::data_format dfmt) override
        {
            if(m_width != static_cast<int>(width) || m_height != static_cast<int>(height)) {
                m_format = convert_channels(channels);
            }

            if(!create(width, height, channels, dfmt)) {
                return false;
            }

            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, m_format, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, m_format, GL_UNSIGNED_BYTE, img_data);
            m_force_update = false;

            return true;
        }

        void update(int width, int height, const void* img_data) override
        {
            bind(0);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            if (width != m_width || height != m_height || m_force_update) {
                m_width = width;
                m_height = height;
                glTexImage2D(GL_TEXTURE_2D, 0, m_format, static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height), 0, m_format, GL_UNSIGNED_BYTE, img_data);
                m_force_update = false;
            } else {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, m_format, GL_UNSIGNED_BYTE, img_data);
            }
        }

        void update(int xoffs, int yoffs, int width, int height, const void* img_data) override
        {
            if (xoffs < 0 || yoffs < 0 || width <= 0 || height <= 0
                || xoffs + width > m_width || yoffs + height > m_height) {
                log_throw("Invalid texture sub-region: ({}, {}, {}x{}), texture size: ({}, {})",
                    xoffs, yoffs, width, height, m_width, m_height);
            }

            if (m_format == GL_INVALID_ENUM)
                log_throw("Unsupported texture format 0x{:04x}", m_format);

            bind(0);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            if (m_force_update) {
                glTexImage2D(GL_TEXTURE_2D, 0, m_format, static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height), 0, m_format, GL_UNSIGNED_BYTE, nullptr);
                m_force_update = false;
            }
            glTexSubImage2D(GL_TEXTURE_2D, 0, xoffs, yoffs, width, height, m_format, GL_UNSIGNED_BYTE, img_data);
        }

        void bind(int bindoffset) override
        { 
            size_t n = 0;
            for(auto id : m_id_list) {
                glActiveTexture(GL_TEXTURE0 + n + bindoffset);
                glBindTexture(GL_TEXTURE_2D, id);
                ++n;
            }

            glActiveTexture(GL_TEXTURE0);
        }

        void destroy() override
        {
            for (auto id : m_id_list) {
                glDeleteTextures(1, &id);
                spdlog::debug("Deleted texture id {}", id);
            }
            m_id_list.clear();
            m_bindpoints.clear();
        }

        std::any bindpoint() override 
        { 
            return m_bindpoints;
        }

        void setSwizzle(texture::swizzles red, texture::swizzles green, texture::swizzles blue, texture::swizzles alpha) override
        {
            m_swizzles[0] = red;
            m_swizzles[1] = green;
            m_swizzles[2] = blue;
            m_swizzles[3] = alpha;
            GLint prevTexture = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTexture);
            for (auto id : m_id_list) {
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, gl_transform_swizzle(red));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, gl_transform_swizzle(green));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, gl_transform_swizzle(blue));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, gl_transform_swizzle(alpha));
            }
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTexture));
        }

        void swizzle(texture::swizzles& red, texture::swizzles& green, texture::swizzles& blue, texture::swizzles& alpha) const override
        {
            red = m_swizzles[0];
            green = m_swizzles[1];
            blue = m_swizzles[2];
            alpha = m_swizzles[3];
        }

        unsigned id() const override
        {
            if(m_id_list.empty()) {
                log_throw("No texture id available.");
            }
            return m_id_list[0];
        }

        void setLodBias(float lodb) override
        {
            m_lod_bias = lodb;
            GLint prev = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
            for (auto id : m_id_list) {
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, m_lod_bias);
            }
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev));
        }

        float lodBias() const override
        {
            return m_lod_bias;
        }

        void setMinFilter(texture::minmag_param minf) override
        {
            m_min_filter = minf;
            GLint prev = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
            for (auto id : m_id_list) {
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(gl_transform_minmag_filter(minf)));
            }
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev));
        }

        texture::minmag_param minFilter() const override
        {
            return m_min_filter;
        }

        void setMagFilter(texture::minmag_param magf) override
        {
            m_mag_filter = magf;
            GLint prev = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
            for (auto id : m_id_list) {
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(gl_transform_minmag_filter(m_mag_filter)));
            }
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev));
        }

        texture::minmag_param magFilter() const override
        {
            return m_mag_filter;
        }

        void setSWrap(texture::wrap_param wrap) override
        {
            m_s_wrap = wrap;
            GLint prev = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
            for (auto id : m_id_list) {
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(gl_transform_wrap(m_s_wrap)));
            }
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev));
        }

        texture::wrap_param sWrap() const override
        {
            return m_s_wrap;
        }

        void setTWrap(texture::wrap_param wrap) override
        {
            m_t_wrap = wrap;
            GLint prev = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
            for (auto id : m_id_list) {
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(gl_transform_wrap(m_t_wrap)));
            }
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev));
        }
        
        texture::wrap_param tWrap() const override 
        {
            return m_t_wrap;
        }

        nlohmann::json toJson() const override
        {
            nlohmann::json result;
            if(m_generate_mipmaps) {
                result["generate_mipmaps"] = m_generate_mipmaps;
            }
            if(m_s_wrap != texture::wrap_param::repeat) {
                result["wrap-s"] = wrap_as_string(m_s_wrap);
            }
            if(m_t_wrap != texture::wrap_param::repeat) {
                result["wrap-t"] = wrap_as_string(m_t_wrap);
            }
            if(m_r_wrap != texture::wrap_param::repeat) {
                result["wrap-r"] = wrap_as_string(m_r_wrap);
            }
            if(m_min_filter != texture::minmag_param::nearest) {
                result["min-filter"] = minmag_as_string(m_min_filter);
            }
            if(m_mag_filter != texture::minmag_param::nearest) {
                result["mag-filter"] = minmag_as_string(m_mag_filter);
            }
            if(core::not_equal(m_lod_bias, 0.0f)) {
                result["lod-bias"] = m_lod_bias;
            }
            if(m_border_color[0] != 0 || m_border_color[1] != 0 || m_border_color[2] != 0 || m_border_color[3] != 0) {
                result["border-color"] = m_border_color;
            }
            if(m_swizzles[0] != texture::swizzles::red 
                || m_swizzles[1] != texture::swizzles::green
                || m_swizzles[2] != texture::swizzles::blue
                || m_swizzles[3] != texture::swizzles::alpha
            ) {
                std::string swizz_str;
                for(auto swizz : m_swizzles) {
                    swizz_str += swizzle_as_string(swizz);
                }
                result["swizzle"] = swizz_str;
            }
            return result;
        }

        toml::value toToml() const override
        {
            toml::value result;
            if(m_generate_mipmaps) {
                result["generate_mipmaps"] = m_generate_mipmaps;
            }
            if(m_s_wrap != texture::wrap_param::repeat) {
                result["wrap-s"] = wrap_as_string(m_s_wrap);
            }
            if(m_t_wrap != texture::wrap_param::repeat) {
                result["wrap-t"] = wrap_as_string(m_t_wrap);
            }
            if(m_r_wrap != texture::wrap_param::repeat) {
                result["wrap-r"] = wrap_as_string(m_r_wrap);
            }
            if(m_min_filter != texture::minmag_param::nearest) {
                result["min-filter"] = minmag_as_string(m_min_filter);
            }
            if(m_mag_filter != texture::minmag_param::nearest) {
                result["mag-filter"] = minmag_as_string(m_mag_filter);
            }
            if(core::not_equal(m_lod_bias, 0.0f)) {
                result["lod-bias"] = m_lod_bias;
            }
            if(m_border_color[0] != 0 || m_border_color[1] != 0 || m_border_color[2] != 0 || m_border_color[3] != 0) {
                result["border-color"] = m_border_color;
            }
            if(m_swizzles[0] != texture::swizzles::red 
                || m_swizzles[1] != texture::swizzles::green
                || m_swizzles[2] != texture::swizzles::blue
                || m_swizzles[3] != texture::swizzles::alpha
            ) {
                std::string swizz_str;
                for(auto swizz : m_swizzles) {
                    swizz_str += swizzle_as_string(swizz);
                }
                result["swizzle"] = swizz_str;
            }
            return result;
        }

    };

} // namespace tr::glapi