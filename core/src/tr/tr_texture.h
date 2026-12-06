#pragma once

#include <any>
#include <string>
#include <string_view>
#include <memory>

#include <glm/glm.hpp>

#include "nlohmann/json.hpp"
#include "toml.hpp"

#include "tr_data_format.h"

namespace tr
{
    class graphics_api;

    class texture_object;
    using texture_object_ptr = std::shared_ptr<texture_object>;

    struct texture_coords
    {
        /// Size of the texture in pixels, width and height.
        glm::ivec2 size{ 0, 0 };
        /// UV coordinates for the texture, bottom-left, top-right.
        float u0{ 0.0f };
        float v0{ 0.0f };
        float u1{ 1.0f };
        float v1{ 1.0f };
    };

    namespace texture
    {
        enum class swizzles { 
            red, green, blue, alpha, zero, one, MAX
        };
        enum class minmag_param { 
            nearest, linear, nearest_mipmap_nearest, nearest_mipmap_linear, linear_mipmap_linear, MAX
        };
        enum class wrap_param {
            clamp_to_edge, clamp_to_border, mirror_clamp_to_edge, repeat, mirrored_repeat, MAX
        };
    }

    class texture_object
    {
    public:
        struct impl
        {
            impl() = default;
            virtual ~impl() = default;
            virtual void bind(int bindoffset) = 0;
            virtual void destroy() = 0;
            virtual std::any bindpoint() = 0;
            virtual bool create(size_t width, size_t height, size_t channels, tr::data_format dfmt) = 0;
            virtual bool create(const nlohmann::json& cfg, size_t width, size_t height, size_t channels, void* img_data) = 0;
            virtual bool create(const toml::value& cfg, size_t width, size_t height, size_t channels, void* img_data) = 0;
            virtual bool load(const void* img_data, size_t width, size_t height, size_t channels, tr::data_format dfmt) = 0;
            virtual void update(int width, int height, const void* img_data) = 0;
            virtual void update(int xoffs, int yoffs, int width, int height, const void* img_data) = 0;
            virtual unsigned id() const = 0;
            virtual void setSwizzle(texture::swizzles red, texture::swizzles green, texture::swizzles blue, texture::swizzles alpha) = 0;
            virtual void swizzle(texture::swizzles& red, texture::swizzles& green, texture::swizzles& blue, texture::swizzles& alpha) const = 0;
            virtual void setLodBias(float lodb) = 0;
            virtual float lodBias() const = 0;
            virtual void setMinFilter(texture::minmag_param minf) = 0;
            virtual texture::minmag_param minFilter() const = 0;
            virtual void setMagFilter(texture::minmag_param magf) = 0;
            virtual texture::minmag_param magFilter() const = 0;
            virtual void setSWrap(texture::wrap_param wrap) = 0;
            virtual texture::wrap_param sWrap() const = 0;
            virtual void setTWrap(texture::wrap_param wrap) = 0;
            virtual texture::wrap_param tWrap() const = 0;
            virtual nlohmann::json toJson() const = 0;
            virtual toml::value toToml() const = 0;
        };

        ~texture_object();

        bool loadSvgFromFile(std::string_view filename, std::string_view stylesheet_file = std::string_view{ });
        bool loadSvgFromMemory(const std::string& data, const std::string& stylesheet = std::string{ });
        bool loadFromFile(std::string_view filename, bool inverted, bool use_rp = true);
        bool loadFromFiles(const std::vector<std::string>& filenames);
        void bind(int bindoffset = 0);
        void destroy();
        template<typename T = size_t> T width() const { return static_cast<T>(m_width); }
        template<typename T = size_t> T height() const { return static_cast<T>(m_height); }
        size_t depth() const { return m_depth; }
        void update(const void* img_data);
        void update(int width, int height, const void* img_data);
        void update(int width, int height, const std::vector<uint8_t>& img_data);
        constexpr void update(int xoffs, int yoffs, int width, int height, const std::vector<uint8_t>& img_data) {
            m_pimpl->update(xoffs, yoffs, width, height, img_data.data());
        }
        void setSwizzle(texture::swizzles red, texture::swizzles green, texture::swizzles blue, texture::swizzles alpha) {
            m_pimpl->setSwizzle(red, green, blue, alpha);
        }
        void swizzle(texture::swizzles& red, texture::swizzles& green, texture::swizzles& blue, texture::swizzles& alpha) const {
            m_pimpl->swizzle(red, green, blue, alpha);
        }
        void setLodBias(float lodb) { m_pimpl->setLodBias(lodb); }
        float lodBias() const { return m_pimpl->lodBias(); }
        void setMinFilter(texture::minmag_param minf) { m_pimpl->setMinFilter(minf); }
        texture::minmag_param minFilter() const { return m_pimpl->minFilter(); }
        void setMagFilter(texture::minmag_param magf) { m_pimpl->setMagFilter(magf); }
        texture::minmag_param magFilter() const { return m_pimpl->magFilter(); }
        void setSWrap(texture::wrap_param wrap) { m_pimpl->setSWrap(wrap); }
        texture::wrap_param sWrap() const { return m_pimpl->sWrap(); }
        void setTWrap(texture::wrap_param wrap) { m_pimpl->setTWrap(wrap); }
        texture::wrap_param tWrap() const { return m_pimpl->tWrap(); }

        bool inverted() const { return m_inverted; }
        void setInvertOnLoad(bool invert = true) { m_inverted = invert; }

        nlohmann::json toJson() const { 
            auto j = m_pimpl->toJson(); 
            j["file"] = m_name; 
            j["inverted"] = m_inverted; 
            return j;
        }
        toml::value toToml() const { 
            auto t = m_pimpl->toToml(); 
            t["file"] = m_name; 
            t["inverted"] = m_inverted; 
            return t;
        }

        unsigned int id() const { return m_pimpl->id(); }

        // Returns an internal identifier which can be used by other internal code
        // such as shaders to specify the uniform.
        std::any bindpoint() const;

        // moveable
        texture_object(texture_object&&) noexcept = default;
        texture_object& operator=(texture_object&&) noexcept = default;

        // and copyable
        texture_object(const texture_object&) noexcept = delete;
        texture_object& operator=(const texture_object&) noexcept = delete;
    private:
        friend class graphics_api;
        using impl_ptr = std::unique_ptr<impl>;
        explicit texture_object(impl_ptr impl, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt);
        explicit texture_object(impl_ptr impl, size_t width, size_t height, size_t channels, tr::data_format dfmt);
        explicit texture_object(impl_ptr impl, std::string_view filename, bool inverted, bool use_rp = true);
        explicit texture_object(impl_ptr impl, const nlohmann::json& cfg);
        explicit texture_object(impl_ptr impl, const toml::value& cfg);

        impl_ptr m_pimpl{ };
        size_t m_width{ 0 };
        size_t m_height{ 0 };
        size_t m_depth{ 0 };
        std::string m_name;
        bool m_inverted{ true };

        texture_object() = delete;
    };

    class texture_atlas
    {
    public:
        ~texture_atlas() = default;
        texture_atlas& addSvgFromFile(std::string_view name, std::string_view filename, size_t width, size_t height, std::string_view stylesheet = std::string_view{ });
        texture_atlas& addSvgFromString(std::string_view name, const std::string& data, size_t width, size_t height, const std::string& stylesheet = std::string{ });
        // add more methods as needed like creating from files, from memory, etc.
        texture_atlas& generateAtlas(graphics_api& gfx, size_t max_width, size_t max_height, tr::data_format format);
        unsigned id() const { return m_texture->id(); }
        const texture_coords& getUVs(std::string_view name) const;
    private:
        struct atlas_data
        {
            std::string name;
            size_t width{ 0 };
            size_t height{ 0 };
            size_t stride{ 0 };
            std::vector<uint8_t> pixel_data;
        };
        friend class graphics_api;
        explicit texture_atlas(std::string_view name);
        texture_atlas() = delete;
        std::string m_name;
        texture_object_ptr m_texture;
        /// Temporary storage of the entries to be packed
        /// This is cleared after the atlas is generated.
        std::vector<atlas_data> m_entries;
        // Map from the name supplied to the UV coordinates in the atlas
        std::map<std::string, texture_coords> m_uvs;
        // XXX We need a higher performance way of accessing the UVs than a map -- to be determined.
    };
    using texture_atlas_ptr = std::shared_ptr<texture_atlas>;
}
