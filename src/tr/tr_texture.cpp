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
};

struct gl_texure_object_impl final : public texture_object_impl
{
    std::vector<unsigned> m_id_list{ };
    std::vector<unsigned> m_bindpoints{ };

    gl_texure_object_impl() {}

    virtual ~gl_texure_object_impl()
    {
        destroy();
    }

    bool load(const void* img_data, size_t width, size_t height, size_t channels, tr::data_format dfmt) override
    {
        // XXX deal with this later.
        (void) dfmt;

        unsigned int texture;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        // set the texture wrapping/filtering options (on the currently bound texture object)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);	
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        if(channels == 1) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, img_data);
            GLint swizzleRgbaParams[4]{ GL_ONE, GL_ONE, GL_ONE, GL_RED };
	        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzleRgbaParams);
        } else if(channels == 3) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, img_data);
        } else if(channels == 4) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, img_data);
        } else {
            spdlog::critical("Unsupported number of channels {} in texture.", channels);
            std::exit(1);
        }
        glGenerateMipmap(GL_TEXTURE_2D);

        m_id_list.emplace_back(texture);
        m_bindpoints.emplace_back(0);
        return true;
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
};

texture_object::texture_object(std::unique_ptr<texture_object_impl> impl, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt)
    : m_pimpl(std::move(impl))
{
    m_width  = width;
    m_height = height;
    const bool load_result = m_pimpl->load(data.data(), width, height, channels, dfmt);
    if(!load_result) {
        spdlog::critical("Failed to create texture from memory.");
        std::exit(1);
    }
}

texture_object::texture_object(std::unique_ptr<texture_object_impl> impl, std::string_view filename, bool inverted)
    : m_pimpl(std::move(impl))
{
    bool load_result{ load_from_file(filename, inverted) };
    if(!load_result) {
        spdlog::critical("Failed to load texture '{}'", filename);
        std::exit(1);
    }
}

texture_object::~texture_object()
{
}

void texture_object::bind()
{
    if(m_pimpl == nullptr) {
        spdlog::critical("implementation was null in texture object.");
        std::exit(1);
    }
    m_pimpl->bind();
}

bool texture_object::load_from_file(std::string_view filename, bool inverted)
{
    if(m_pimpl == nullptr) {
        spdlog::critical("implementation was null in texture object.");
        std::exit(1);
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
        std::exit(1);
    }

    m_width  = static_cast<size_t>(width);
    m_height = static_cast<size_t>(height);
    bool load_result = m_pimpl->load(img_data, width, height, channel_cnt, data_format::UINT8);// XXX fixme the data format is incorrect.
    stbi_image_free(img_data);

    // Return success if texture loaded
    return load_result;
}

void texture_object::destroy()
{
    if(m_pimpl == nullptr) {
        spdlog::critical("implementation was null in texture object.");
        std::exit(1);
    }
    
    m_pimpl->destroy();
    m_width = 0;
    m_height = 0;
}

std::any texture_object::bindpoint() const
{
    return m_pimpl->bindpoint();
}

texture_object_ptr texture_object::create(std::string_view api, std::string_view filename, bool inverted)
{
    if(api == "opengl") {
        auto impl = std::unique_ptr<gl_texure_object_impl>(new gl_texure_object_impl);
        return std::make_shared<texture_object>(texture_object(std::move(impl), filename, inverted));
    } else {
        spdlog::critical("Unrecognised graphics pipeline given {}.", api);
        std::exit(1);
    }
}

texture_object_ptr texture_object::create_from_memory(std::string_view api, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt)
{
    if(api == "opengl") {
        auto impl = std::unique_ptr<gl_texure_object_impl>(new gl_texure_object_impl);
        return std::make_shared<texture_object>(texture_object(std::move(impl), data, width, height, channels, dfmt));
    } else {
        spdlog::critical("Unrecognised graphics pipeline given {}.", api);
        std::exit(1);
    }
}

}
