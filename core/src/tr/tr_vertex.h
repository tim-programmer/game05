#pragma once

#include <memory>
#include <string_view>
#include <vector>
#include <utility>

#include "tr_data_format.h"

namespace tr {

enum class vertex_format_conversion
{
    // no normalisation is applied, an integer is an integer.
    integer,
    // conversion from 0-1.0 range is applied.
    float_range,
    // conversion from 255 to 255.0 is applied, no scaling.
    float_direct,
};

class vertex_format
{
public:
    // Non-normalised format, only supports float types.
    explicit vertex_format(std::string_view name, int attrib, int count, data_format type, int offset);
    explicit vertex_format(std::string_view name, int attrib, int count, data_format type, vertex_format_conversion conversion, int offset);
    ~vertex_format() {}
    /// @brief Name of the attribute, for debug purposes.
    std::string m_name{ };
    /// @brief Must match the attribute defined in the shader.
    int m_attrib{ 0 };
    /// @brief Count of the number of elements \c data_format that are represented.
    int m_count{ 0 };
    /// @brief The basic data type of the vertex.
    data_format m_type{ data_format::FLOAT32 };
    /// @brief How the data is converted/normaised, if anything is to be applied.
    vertex_format_conversion m_conversion{ vertex_format_conversion::float_direct };
    /// @brief Offset, in bytes, to the vertex attribute data.
    int m_offset{ 0 };
    /// @brief How many verticies to advance when doing instanced rendering.
    int m_divisor{ 0 };
    /// @brief Binding index to use, if supported.
    int m_binding_index{ 0 };
private:
    vertex_format() = delete;
};

using vertex_format_list_t = std::vector<vertex_format>;

struct vertex_specifier
{
    vertex_specifier(size_t stride, const vertex_format_list_t& fmts, size_t elements = 0);
    /// @brief The distance, in bytes, from one element to the next.
    size_t m_stride = 0;
    /// @brief The number of vertex that are going to be used.
    size_t m_elements = 0;
    vertex_format_list_t m_vformats{ };
};

struct vertex_object_impl;

class vertex_object
{
public:
    enum class update_type
    {
        /// @brief Update the vertex data.
        vertex,
        /// @brief Update the index data.
        index,
    };
    
    virtual ~vertex_object();
    void bind() const;
    void draw(size_t instance_count = 0) const;

    //void add(size_t stride, const vertex_format_list_t& fmts, size_t elements_ = 0);
    template<typename T>
    void add(const vertex_format_list_t& fmts, size_t elements = 0)
    {
        m_fmts.emplace_back(sizeof(T), fmts, elements);
    }

    // Overload for no stride, useful for structure of arrays implementation.
    void add(const vertex_format_list_t& fmts, size_t elements = 0)
    {
        m_fmts.emplace_back(0, fmts, elements);
    }

    bool build(bool indexed, tr::data_format dfmt = tr::data_format::UINT32, size_t index_size = 0);

    template<typename T>
    void update(size_t index, const std::vector<T>& data)
    {
        update(update_type::vertex, index, data.data(), data.size(), sizeof(T));
    }
    template<typename T>
    void update(const std::vector<T>& data)
    {
        update(update_type::index, data.size(), data.data(), data.size(), sizeof(T));
    }

    void update(update_type type, size_t index, const void *buffer, size_t count, size_t stride);

    void set_primitive(primitive prim);

    // moveable
    vertex_object(vertex_object && rhs) noexcept = default;
    vertex_object& operator=(vertex_object && rhs) noexcept = default;

    friend class pipeline_factory;
private:
    vertex_object() = delete;
    static vertex_object create(std::string_view pipeline);
    explicit vertex_object(std::unique_ptr<vertex_object_impl> impl);
    std::unique_ptr<vertex_object_impl> m_pimpl{ };
    /// @brief The vertex formats that are used by this vertex object.
    /// @note The vertex formats are used to describe the vertex data that is going to be used by the vertex object.
    std::vector<vertex_specifier> m_fmts{ };
    /// @brief If the vertex object is indexed or not.
    /// @note If this is true, the \c index_size_ must be set to a non-zero value.
    bool m_indexed = false;
    /// @brief The size of the index buffer, in bytes.
    size_t m_index_size = 0;
    /// @brief The data format of the index buffer.
    tr::data_format m_index_data_format = tr::data_format::UINT32;

    // We do not want to copy instances of the vertex object, so delete the constructor and assignment.
    vertex_object(const vertex_object& rhs) = delete;
    vertex_object& operator=(const vertex_object& rhs) = delete;
};

}