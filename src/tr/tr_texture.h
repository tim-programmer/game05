#pragma once

#include <any>
#include <string>
#include <string_view>
#include <memory>

#include "tr_data_format.h"

namespace tr
{

struct texture_object_impl;

class texture_object;
using texture_object_ptr = std::shared_ptr<texture_object>;

class texture_object
{
public:
    enum class swizzles{ RED, GREEN, BLUE, ALPHA, ZERO, ONE };

    ~texture_object();

    bool load_from_file(std::string_view filename, bool inverted);
    bool load_from_files(const std::vector<std::string>& filenames);
    void bind();
    void destroy();
    template<typename T = size_t> T width() const { return static_cast<T>(m_width); }
    template<typename T = size_t> T height() const { return static_cast<T>(m_height); }
    size_t depth() const { return m_depth; }
    void update(const void* img_data);
    void update(int width, int height, const void* img_data);
    void update(int width, int height, const std::vector<uint8_t>& img_data);
    void swizzle(swizzles red, swizzles green, swizzles blue, swizzles alpha);

    // Returns an internal identifier which can be used by other internal code
    // such as shaders to specify the uniform.
    std::any bindpoint() const;

    // moveable
    texture_object(texture_object&&) noexcept = default;
    texture_object& operator=(texture_object&&) noexcept = default;

    // and copyable
    texture_object(const texture_object&) noexcept = delete;
    texture_object& operator=(const texture_object&) noexcept = delete;

    friend class pipeline_factory;
private:
    static texture_object_ptr create(std::string_view api, std::string_view filename, bool inverted);
    static texture_object_ptr create_from_memory(std::string_view api, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt);
    static texture_object_ptr create_empty_texture(std::string_view api, size_t width, size_t height, size_t channels, tr::data_format dfmt);
    explicit texture_object(std::unique_ptr<texture_object_impl> impl, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt);
    explicit texture_object(std::unique_ptr<texture_object_impl> impl, size_t width, size_t height, size_t channels, tr::data_format dfmt);
    explicit texture_object(std::unique_ptr<texture_object_impl> impl, std::string_view filename, bool inverted);

    std::unique_ptr<texture_object_impl> m_pimpl{ };
    size_t m_width{ 0 };
    size_t m_height{ 0 };
    size_t m_depth{ 0 };

    texture_object() = delete;
};

}
