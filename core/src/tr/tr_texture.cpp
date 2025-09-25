#include <map>
#include <string>

#include <glad/gl.h>
#include <spdlog/spdlog.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "tr_texture.h"
#include "resource.h"

namespace tr
{

    // I'm in two minds of whether we should cache textures against filename.
    // Since we might(??) want to create a texture with different parameters but using the
    // same file.
    // using texture_map = std::map<std::string, texture_object>;

    // texture_map& texture_list()
    // {
    //     static texture_map tm;
    //     return tm;
    // }

    struct texture_object_impl
    {
        texture_object_impl() = default;
        virtual ~texture_object_impl() = default;
        virtual void bind() = 0;
        virtual void destroy() = 0;
        virtual std::any bindpoint() = 0;
        virtual bool load(const void* img_data, size_t width, size_t height, size_t channels, tr::data_format dfmt) = 0;
        virtual void update(int width, int height, const void* img_data) = 0;
        virtual void update(int xoffs, int yoffs, int width, int height, const void* img_data) = 0;
        virtual bool create(size_t width, size_t height, size_t channels, tr::data_format dfmt) = 0;
        virtual void swizzle(texture_object::swizzles red, texture_object::swizzles green, texture_object::swizzles blue, texture_object::swizzles alpha) = 0;
    };

    namespace {
        GLenum gl_transform_swizzle(texture_object::swizzles swizzle)
        {
            switch (swizzle)
            {
                case texture_object::swizzles::RED:     return GL_RED;
                case texture_object::swizzles::GREEN:   return GL_GREEN;
                case texture_object::swizzles::BLUE:    return GL_BLUE;
                case texture_object::swizzles::ALPHA:   return GL_ALPHA;
                case texture_object::swizzles::ZERO:    return GL_ZERO;
                case texture_object::swizzles::ONE:     return GL_ONE;
                default:
                    spdlog::critical("Unrecognised swizzle given {}.", static_cast<int>(swizzle));
                    throw std::runtime_error("");
                break;
            }
        }
    }

    struct gl_texure_object_impl final : public texture_object_impl
    {
        std::vector<unsigned> m_id_list{ };
        std::vector<unsigned> m_bindpoints{ };
        int m_width{ 0 };
        int m_height{ 0 };
        GLenum m_format{ GL_INVALID_ENUM };
        bool m_force_update{ true };

        gl_texure_object_impl() {}

        virtual ~gl_texure_object_impl()
        {
            destroy();
        }

        GLenum convert_channels(size_t channels) const 
        {
            return channels == 1 ? GL_RED : channels == 3 ? GL_RGB : channels == 4 ? GL_RGBA : GL_INVALID_ENUM;
        }

        bool create(size_t width, size_t height, size_t channels, tr::data_format dfmt) override
        {
            m_width = width;
            m_height = height;
            m_format = convert_channels(channels);
            if(m_format == GL_INVALID_ENUM) {
                spdlog::critical("Failed to create empty opengl texture.");
                throw std::runtime_error("");
            }

            // XXX deal with this later.
            (void) dfmt;

            unsigned int texture;
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            // set the texture wrapping/filtering options (on the currently bound texture object)
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);	
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            // glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            // glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            // glGenerateMipmap(GL_TEXTURE_2D);

            m_id_list.emplace_back(texture);
            m_bindpoints.emplace_back(0);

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

            update(0, 0, width, height, img_data);

            return true;
        }

        void update(int width, int height, const void* img_data) override
        {
            update(0, 0, width, height, img_data);
        }

        void update(int xoffs, int yoffs, int width, int height, const void* img_data) override
        {
            // Indicates whether we need  to do a TexImage or SubTexImage
            bool rebuild_texture = false;
            if(m_width != width || m_height != height || xoffs != 0 || yoffs != 0) {
                rebuild_texture = true;
                m_width = width;
                m_height = height;
            }

            if(xoffs >= m_width || yoffs >= m_height || xoffs < 0 || yoffs < 0) {
                spdlog::critical("Invalid texture offset: ({}, {}), texture size: ({}, {})", xoffs, yoffs, m_width, m_height);
                throw std::runtime_error("");
            }

            if(m_format == GL_INVALID_ENUM) {
                spdlog::critical("Unsupported texture format 0x{:04x}", m_format);
                throw std::runtime_error("");
            }

            bind();
            if(rebuild_texture || m_force_update) {
                glTexImage2D(GL_TEXTURE_2D, 0, m_format == GL_RED ? GL_RED : GL_RGBA, width, height, 0, m_format, GL_UNSIGNED_BYTE, img_data);
                m_force_update = false;
            } else {
                glTexSubImage2D(m_id_list.front(), 0, xoffs, yoffs, width, height, m_format, GL_UNSIGNED_BYTE, img_data);
            }
        }

        void bind() override
        { 
            size_t n = 0;
            for(auto id : m_id_list) {
                glActiveTexture(GL_TEXTURE0 + n);
                glBindTexture(GL_TEXTURE_2D, id);
                ++n;
            }

            glActiveTexture(GL_TEXTURE0);
        }

        void destroy() override
        {
            for(auto id : m_id_list) {
                glDeleteTextures(1, &id);
            }
            m_id_list.clear();
        }

        std::any bindpoint() override 
        { 
            return m_bindpoints;
        }

        void swizzle(texture_object::swizzles red, texture_object::swizzles green, texture_object::swizzles blue, texture_object::swizzles alpha) override
        {
            for(auto id : m_id_list) {
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, gl_transform_swizzle(red));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, gl_transform_swizzle(green));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, gl_transform_swizzle(blue));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, gl_transform_swizzle(alpha));
            }
        }
    };

    /**
     * @brief Construct a texture object from raw image data.
     *
     * @param impl The implementation of the texture object.
     * @param data The raw image data.
     * @param width The width of the texture.
     * @param height The height of the texture.
     * @param channels The number of channels in the texture.
     * @param dfmt The data format of the texture.
     *
     * If the texture fails to load, the program will exit with an error message.
     */
    texture_object::texture_object(std::unique_ptr<texture_object_impl> impl, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt)
        : m_pimpl(std::move(impl))
    {
        m_width  = width;
        m_height = height;
        const bool load_result = m_pimpl->load(data.data(), width, height, channels, dfmt);
        if(!load_result) {
            spdlog::critical("Failed to create texture from memory.");
            throw std::runtime_error("");
        }
    }

    /**
     * @brief Construct a texture object from raw image data.
     *
     * @param impl The implementation of the texture object.
     * @param data The raw image data.
     * @param width The width of the texture.
     * @param height The height of the texture.
     * @param channels The number of channels in the texture.
     * @param dfmt The data format of the texture.
     *
     * If the texture fails to load, the program will exit with an error message.
     */
    texture_object::texture_object(std::unique_ptr<texture_object_impl> impl, size_t width, size_t height, size_t channels, tr::data_format dfmt)
        : m_pimpl(std::move(impl))
        , m_width(width)
        , m_height(height)
    {
        const bool result = m_pimpl->create(m_width, m_height, channels, dfmt);
        if(!result) {
            spdlog::critical("Failed to create empty texture.");
            throw std::runtime_error("");
        }
    }

    texture_object::texture_object(std::unique_ptr<texture_object_impl> impl, std::string_view filename, bool inverted)
        : m_pimpl(std::move(impl))
    {
        bool load_result{ load_from_file(filename, inverted) };
        if(!load_result) {
            spdlog::critical("Failed to load texture '{}'", filename);
            throw std::runtime_error("");
        }
    }

    texture_object::~texture_object()
    {
    }

    void texture_object::bind()
    {
        if(m_pimpl == nullptr) {
            spdlog::critical("implementation was null in texture object.");
            throw std::runtime_error("");
        }
        m_pimpl->bind();
    }

    bool texture_object::load_from_file(std::string_view filename, bool inverted)
    {
        if(m_pimpl == nullptr) {
            spdlog::critical("implementation was null in texture object.");
            throw std::runtime_error("");
        }

        // load file data
        auto data = resource::load_binary(filename);

        if(inverted) {
            stbi_set_flip_vertically_on_load(true);
        }

        int width, height, channel_cnt;
        // load and generate the texture
        stbi_uc* img_data = stbi_load_from_memory(data.data(), data.size(), &width, &height, &channel_cnt, 0);

        if(!img_data) {
            spdlog::critical("Error processing image data.");
            throw std::runtime_error("");
        }

        m_width  = static_cast<size_t>(width);
        m_height = static_cast<size_t>(height);
        bool load_result = m_pimpl->load(img_data, width, height, channel_cnt, data_format::UINT8);// XXX fixme the data format is incorrect.
        stbi_image_free(img_data);

        // Return success if texture loaded
        return load_result;
    }

    void texture_object::update(const void* img_data)
    {
        m_pimpl->update(m_width, m_height, img_data);
    }

    void texture_object::update(int width, int height, const std::vector<uint8_t>& img_data)
    {
        m_width = width;
        m_height = height;
        m_pimpl->update(m_width, m_height, img_data.data());
    }

    void texture_object::update(int width, int height, const void* img_data)
    {
        m_width = width;
        m_height = height;
        m_pimpl->update(m_width, m_height, img_data);
    }

    void texture_object::destroy()
    {
        if(m_pimpl == nullptr) {
            spdlog::critical("implementation was null in texture object.");
            throw std::runtime_error("");
        }
        
        m_pimpl->destroy();
        m_width = 0;
        m_height = 0;
    }

    std::any texture_object::bindpoint() const
    {
        return m_pimpl->bindpoint();
    }

    void texture_object::swizzle(swizzles red, swizzles green, swizzles blue, swizzles alpha)
    {
        m_pimpl->swizzle(red, green, blue, alpha);
    }

    texture_object_ptr texture_object::create(std::string_view api, std::string_view filename, bool inverted)
    {
        if(api == "opengl") {
            auto impl = std::unique_ptr<gl_texure_object_impl>(new gl_texure_object_impl);
            return std::make_shared<texture_object>(texture_object(std::move(impl), filename, inverted));
        } else {
            spdlog::critical("Unrecognised graphics pipeline given {}.", api);
            throw std::runtime_error("");
        }
    }

    texture_object_ptr texture_object::create_from_memory(std::string_view api, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt)
    {
        if(api == "opengl") {
            auto impl = std::unique_ptr<gl_texure_object_impl>(new gl_texure_object_impl);
            return std::make_shared<texture_object>(texture_object(std::move(impl), data, width, height, channels, dfmt));
        } else {
            spdlog::critical("Unrecognised graphics pipeline given {}.", api);
            throw std::runtime_error("");
        }
    }

    texture_object_ptr texture_object::create_empty_texture(std::string_view api, size_t width, size_t height, size_t channels, tr::data_format dfmt)
    {
        if(api == "opengl") {
            auto impl = std::unique_ptr<gl_texure_object_impl>(new gl_texure_object_impl);
            return std::make_shared<texture_object>(texture_object(std::move(impl), width, height, channels, dfmt));
        } else {
            spdlog::critical("Unrecognised graphics pipeline given {}.", api);
            throw std::runtime_error("");
        }
    }

}
