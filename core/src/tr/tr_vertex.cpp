#include <ranges>

#include <glad/gl.h>
#include <spdlog/spdlog.h>

#include "tr_vertex.h"

namespace tr {

GLenum data_format_to_gl(data_format t)
{
    switch(t)
    {
        case data_format::INT8:                  return GL_BYTE;
        case data_format::UINT8:                 return GL_UNSIGNED_BYTE;
        case data_format::INT16:                 return GL_SHORT;
        case data_format::UINT16:                return GL_UNSIGNED_SHORT;
        case data_format::INT32:                 return GL_INT;
        case data_format::UINT32:                return GL_UNSIGNED_INT;
        case data_format::FLOAT16:               return GL_HALF_FLOAT;
        case data_format::FLOAT32:               return GL_FLOAT;
        case data_format::FIXED16:               return GL_FIXED;
        case data_format::INT_2_10_10_10_REV:    return GL_INT_2_10_10_10_REV;
        case data_format::UINT_2_10_10_10_REV:   return GL_UNSIGNED_INT_2_10_10_10_REV;
        case data_format::UINT_11F_10F_10F_REV:  return GL_UNSIGNED_INT_10F_11F_11F_REV;
        case data_format::BGRA:                  return GL_BGRA;
        case data_format::MAT4:                  return GL_FLOAT;
        case data_format::RGBA:                  return GL_RGBA;
    }
    spdlog::critical("Unable to convert from the given vertex format {}", static_cast<unsigned>(t));
    throw std::runtime_error("");
    return GL_FALSE;
}

GLenum primitive_to_gl(primitive p)
{
    switch(p)
    {
        case primitive::points:             return GL_POINTS;
        case primitive::lines:              return GL_LINES;
        case primitive::line_strips:        return GL_LINE_STRIP;
        case primitive::line_loops:         return GL_LINE_LOOP;
        case primitive::triangles:          return GL_TRIANGLES;
        case primitive::triangle_strips:    return GL_TRIANGLE_STRIP;
        case primitive::patches:            return GL_PATCHES;
    }
    spdlog::critical("Unable to convert from the given primitive type {}", static_cast<unsigned>(p));
    throw std::runtime_error("");
    return GL_FALSE;
}

struct vertex_object_impl
{
    virtual ~vertex_object_impl() = default;
    virtual bool build(bool indexed, data_format index_data_format, size_t index_size_bytes, const std::vector<vertex_specifier>& fmts) = 0;
    virtual void draw(bool indexed, size_t instance_count) = 0;
    virtual void update(vertex_object::update_type type, size_t index, const void* buffer, size_t count, size_t length) = 0;
    virtual void bind() const = 0;
    virtual void set_primitive(primitive prim) = 0;
};


struct gl_vertex_object_impl : public vertex_object_impl
{
    enum class vertex_update
    {
        none,
        dirty,
        rebuild,
    };

    std::vector<std::vector<uint8_t>> m_vertex_buffers{ };
    std::vector<size_t> m_cumulative_length{ };
    std::vector<uint8_t> m_index_buffer{ };
    std::vector<size_t> m_stride{ };

    unsigned m_vao{ 0 };
    std::vector<unsigned> m_vbo{ };
    unsigned m_ibo{ 0 };
    GLenum m_primitive{ GL_TRIANGLES };
    GLenum m_index_format{ GL_UNSIGNED_INT };
    size_t m_indicies{ 0 };
    size_t m_vertex_count{ 0 };
    bool m_index_built{ false };

    /// @brief If the vertex buffers have been populated with data.
    bool m_buffers_populated{ false };

    /// @brief If the index buffer has been modified since the last draw call.
    bool m_index_dirty{ true };
    /// @brief If the vertex buffers have been modified since the last draw call.
    std::vector<vertex_update> m_vertex_dirty{ vertex_update::none };

    /// @brief Check VAO is bound before draw call.
    mutable bool vao_bound{ false };

    gl_vertex_object_impl()
    {
        // GLAD_GL_ARB_direct_state_access = 0; 
        // GLAD_GL_ARB_vertex_attrib_binding = 0; 
        // GLAD_GL_ARB_buffer_storage = 0;

        if(GLAD_GL_ARB_direct_state_access) {
            spdlog::info("Direct state access support enabled.");
        }
        if(GLAD_GL_ARB_vertex_attrib_binding) {
            spdlog::info("Vertex attribute binding support enabled.");
        }
        if(GLAD_GL_ARB_buffer_storage) {
            spdlog::info("Buffer storage support enabled.");
     
        }
    }
    virtual ~gl_vertex_object_impl()
    {
        glDeleteBuffers(1, &m_ibo);
        glDeleteBuffers(m_vertex_buffers.size(), m_vbo.data());
        glDeleteVertexArrays(1, &m_vao);
    }

    // Abstract write structured data to the vertex buffer.
    void update(vertex_object::update_type type, size_t index, const void* buffer, size_t count, size_t length) override
    {
        if(type == vertex_object::update_type::vertex) {
            // should think of a better abstraction for writing the indicies.
            if(m_vertex_buffers[index].size() < count) {
                m_vertex_dirty[index] = vertex_update::dirty;
            } else {
                m_vertex_dirty[index] = vertex_update::rebuild;
            }
            m_vertex_buffers[index].assign(static_cast<const uint8_t*>(buffer), static_cast<const uint8_t*>(buffer) + (length * count));
            
            // XXX m_vertex_count should be an array?!??!
            m_vertex_count = count;
        } else if(type == vertex_object::update_type::index) {
            m_index_dirty = true;
            if(m_index_buffer.size() < count) {
                m_index_built = false;
            }
            m_index_buffer.assign(static_cast<const uint8_t*>(buffer), static_cast<const uint8_t*>(buffer) + (length * count));
            m_indicies = index;
        } else {
            spdlog::critical("Unknown update type specified: {}", static_cast<unsigned>(type));
            throw std::runtime_error("");
        }
    }

    void set_primitive(primitive prim) override
    {
        m_primitive = primitive_to_gl(prim);
    }

    void bind() const override
    {
        vao_bound = true;
        // Bind the vertex array object, so it is available for the draw call.
        glBindVertexArray(m_vao);
    }

    void draw(bool indexed, size_t instance_count) override
    {
        // Bind the vertex array object, so it is available for the draw call.
        if(!vao_bound) {
            spdlog::critical("VAO must be bound before draw call.");
            throw std::runtime_error("");
        }
        vao_bound = false;

        // We need to validate that the vertex buffers have been built before we can draw.
        if(!m_buffers_populated) {
            m_buffers_populated = true;
            m_cumulative_length[0] = 0;
            for(size_t n = 0; n < m_vertex_buffers.size(); ++n) {
                if(m_vertex_buffers[n].empty()) {
                    spdlog::critical("Vertex buffer {} is empty, cannot draw.", n);
                    throw std::runtime_error("");
                }
                if(m_vertex_dirty[n] != vertex_update::none) {
                    m_cumulative_length[1 + n] = m_vertex_buffers[n].size();
                } else {
                    m_buffers_populated = false;
                }

                m_vertex_dirty[n] = vertex_update::rebuild;
            }

            if(!m_buffers_populated) {
                spdlog::critical("Vertex buffers have not been populated, cannot draw.");
                throw std::runtime_error("");
            }

            // Buffer the vertex data, allocating the buffers.
            // if(GLAD_GL_ARB_direct_state_access) {
            //     for(size_t n = 0; n < m_vertex_buffers.size(); ++n) {
            //         if(GLAD_GL_ARB_vertex_attrib_binding) {
            //             glNamedBufferData(m_vbo[n], m_vertex_buffers[n].size(), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
            //         } else {
            //             glNamedBufferData(m_vbo[0], m_cumulative_length.back(), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
            //         }
            //         m_vertex_dirty[n] = vertex_update::none;
            //     }
            // } else {
            //     for(size_t n = 0; n < m_vertex_buffers.size(); ++n) {
            //         glBindBuffer(GL_ARRAY_BUFFER, m_vbo[n]);
            //         if(GLAD_GL_ARB_vertex_attrib_binding) {
            //             glBufferData(GL_ARRAY_BUFFER, m_vertex_buffers[n].size(), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
            //         } else {
            //             glBufferData(GL_ARRAY_BUFFER, m_cumulative_length.back(), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
            //         }
            //         m_vertex_dirty[n] = vertex_update::none;
            //     }
            // }
        }

        // Update the opengl vertex if buffers have been modified.
        // Either glBufferSubData() or glNamedBufferSubData()
        for(size_t n = 0; n < m_vertex_buffers.size(); ++n) {
            if(m_vertex_dirty[n] != vertex_update::none) {
                // If we have GL_ARB_direct_state_access then we can use glNamedBufferSubData() to update the buffer.
                if(GLAD_GL_ARB_direct_state_access) {
                    if(GLAD_GL_ARB_vertex_attrib_binding) {
                        if(m_vertex_dirty[n] == vertex_update::rebuild) {
                            glNamedBufferData(m_vbo[n], m_vertex_buffers[n].size(), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
                        } else {
                            glNamedBufferSubData(m_vbo[n], 0, m_vertex_buffers[n].size(), m_vertex_buffers[n].data());
                        }
                        
                    } else {
                        if(m_vertex_dirty[n] == vertex_update::rebuild) {
                            glNamedBufferData(m_vbo[0], m_cumulative_length[n], m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
                        } else {
                            glNamedBufferSubData(m_vbo[0], m_cumulative_length[n], m_vertex_buffers[n].size(), m_vertex_buffers[n].data());
                        }
                    }
                } else {
                    glBindBuffer(GL_ARRAY_BUFFER, m_vbo[n]);
                    if(GLAD_GL_ARB_vertex_attrib_binding) {
                        if(m_vertex_dirty[n] == vertex_update::rebuild) {
                            glBufferData(GL_ARRAY_BUFFER, m_vertex_buffers[n].size(), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
                        } else {
                            glBufferSubData(GL_ARRAY_BUFFER, 0, m_vertex_buffers[n].size(), m_vertex_buffers[n].data());
                        }
                    } else {
                        if(m_vertex_dirty[n] == vertex_update::rebuild) {
                            glBufferData(GL_ARRAY_BUFFER, m_cumulative_length.back(), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
                        } else {
                            glBufferSubData(GL_ARRAY_BUFFER, m_cumulative_length[n], m_vertex_buffers[n].size(), m_vertex_buffers[n].data());
                        }
                    }
                }
                m_vertex_dirty[n] = vertex_update::none;
            }
        }

        // Update the index buffer if it has been modified.
        if(indexed && m_index_dirty) {
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
            if(GLAD_GL_ARB_direct_state_access) {
                if(!m_index_built) {
                    glNamedBufferData(m_ibo, m_index_buffer.size(), m_index_buffer.data(), GL_DYNAMIC_DRAW);
                } else {
                    glNamedBufferSubData(m_ibo, 0, m_index_buffer.size(), m_index_buffer.data());
                }
            } else {
                if(!m_index_built) {
                    glBufferData(GL_ELEMENT_ARRAY_BUFFER, m_index_buffer.size(), m_index_buffer.data(), GL_DYNAMIC_DRAW);
                } else {
                    glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, m_index_buffer.size(), m_index_buffer.data());
                }
            }
            m_index_dirty = false;
            m_index_built = true;
        }        

        // Draw call, n.b. all draw calls use indexing.
        if(instance_count > 0) {
            if(indexed) {
                glDrawElementsInstanced(m_primitive, m_indicies, m_index_format, nullptr, instance_count);
            } else {
                glDrawArraysInstanced(m_primitive, 0, m_vertex_count, instance_count);
            }
        } else {
            if(indexed) {
                glDrawElements(m_primitive, m_indicies, m_index_format, nullptr);
            } else {
                glDrawArrays(m_primitive, 0, m_vertex_count);
            }
        }
    }

    bool build(bool indexed, data_format index_data_format, size_t index_size_bytes, const std::vector<vertex_specifier>& fmts) override
    {
        m_index_format = data_format_to_gl(index_data_format);

        // The calling function should garauntee that fmts isn't empty.
        // It's in the contract.

        // Generate buffers based on the number of format lists passed in.
        // should be one singular vertex buffer if no GLAD_GL_ARB_vertex_attrib_binding
        if(GLAD_GL_ARB_vertex_attrib_binding) {
            m_cumulative_length.resize(fmts.size() + 1);
            m_vertex_buffers.resize(fmts.size());
            m_vertex_dirty.resize(fmts.size());
            m_vbo.resize(fmts.size());
            glGenBuffers(fmts.size(), m_vbo.data());
        } else {
            m_cumulative_length.resize(2);
            m_vertex_buffers.resize(1);
            m_vertex_dirty.resize(1);
            m_vbo.resize(1);
            glGenBuffers(1, m_vbo.data());
        }
        
        // Create a Vertex Array
        glGenVertexArrays(1, &m_vao);
        glBindVertexArray(m_vao);

        // if we had GL_ARB_buffer_storage and we knew the size of the index buffer in advance we can
        // create the buffer and optionally assign data to it.
        // Would require passing in the data size from the interface api though, which is doable.
        // N.B. if we needed to change the buffer size then we would need to destroy the buffer index and re-create it.
        if(indexed) {
            if(GLAD_GL_ARB_buffer_storage) {
                glCreateBuffers(1, &m_ibo);
                if(index_size_bytes > 0) {
                    if(GLAD_GL_ARB_direct_state_access) {
                        glVertexArrayElementBuffer(m_vao, m_ibo);
                        glNamedBufferStorage(m_ibo, index_size_bytes, NULL, GL_DYNAMIC_STORAGE_BIT);
                    } else {
                        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
                        glBufferStorage(GL_ELEMENT_ARRAY_BUFFER, index_size_bytes, NULL, GL_DYNAMIC_STORAGE_BIT);
                    }
                    m_index_built = true;
                } else {
                    if(GLAD_GL_ARB_direct_state_access) {
                        glVertexArrayElementBuffer(m_vao, m_ibo);
                    } else {
                        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
                    }
                }
            } else {
                glGenBuffers(1, &m_ibo);
                if(GLAD_GL_ARB_direct_state_access) {
                    glVertexArrayElementBuffer(m_vao, m_ibo);
                } else {
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
                }
            }

            // Resize the underlying index buffer if we know the size
            if(index_size_bytes > 0) {
                m_index_buffer.resize(index_size_bytes);
            }
        }

        for (auto [fmt, buff, vbuffer] : std::views::zip(fmts, m_vbo, m_vertex_buffers)) {
            m_stride.emplace_back(fmt.m_stride);
            // Resize the individual buffers if the elements are specified.
            if(GLAD_GL_ARB_vertex_attrib_binding) {
                if(fmt.m_elements != 0) {
                    vbuffer.resize(fmt.m_elements * fmt.m_stride);
                }
            }

            glBindBuffer(GL_ARRAY_BUFFER, buff);

            if(GLAD_GL_ARB_direct_state_access && GLAD_GL_ARB_vertex_attrib_binding) {
                // Direct state access means not binding the buffer before use.
                for(auto& attrib : fmt.m_vformats) {
                    GLenum atype = data_format_to_gl(attrib.m_type);
                    size_t iterations = 1;
                    if(attrib.m_type == data_format::MAT4) {
                        // special handling for mat4, as it takes up 4 attributes.
                        // n.b. data_format_to_gl will convert it to the float type already.
                        iterations = 4;
                    }
                    for(size_t n = 0; n != iterations; ++n) {
                        glEnableVertexArrayAttrib(m_vao, attrib.m_attrib + n);
                        if(attrib.m_conversion == vertex_format_conversion::integer) {
                            glVertexAttribIFormat(attrib.m_attrib, 
                            attrib.m_count,
                            atype, 
                            attrib.m_offset);
                        } else {
                            glVertexArrayAttribFormat(m_vao, 
                                attrib.m_attrib + n, 
                                (attrib.m_type == data_format::MAT4) ? 4 : attrib.m_count, 
                                atype, 
                                attrib.m_conversion == vertex_format_conversion::float_range ? GL_TRUE : GL_FALSE, 
                                attrib.m_offset + n * sizeof(float) * 4);
                        }
                        glVertexArrayAttribBinding(m_vao, attrib.m_attrib + n, attrib.m_binding_index + n);
                        spdlog::debug("For '{}' binding attribute {} to {}", attrib.m_name, attrib.m_attrib, attrib.m_binding_index);
                        glVertexArrayVertexBuffer(m_vao, attrib.m_binding_index + n, buff, 0, fmt.m_stride);
                        spdlog::debug("For '{}' binding VBO {} to binding index {} with stride {}", attrib.m_name, buff, attrib.m_binding_index, fmt.m_stride);
                        glVertexArrayBindingDivisor(m_vao, attrib.m_binding_index + n, attrib.m_divisor);
                        spdlog::debug("For '{}' setting binding index {} divisor to {}", attrib.m_name, attrib.m_binding_index, attrib.m_divisor);
                    }
                }

            } else if(GLAD_GL_ARB_vertex_attrib_binding) {
                // seperate attribute binding, but no direct state access.
                for(auto& attrib : fmt.m_vformats) {
                    GLenum atype = data_format_to_gl(attrib.m_type);
                    glEnableVertexAttribArray(attrib.m_attrib);
                    if(attrib.m_conversion == vertex_format_conversion::integer) {
                        glVertexAttribIFormat(attrib.m_attrib, 
                        attrib.m_count, 
                        atype, 
                        attrib.m_offset);
                    } else {
                        glVertexAttribFormat(attrib.m_attrib, 
                            attrib.m_count, 
                            atype, 
                            attrib.m_conversion == vertex_format_conversion::float_range ? GL_TRUE : GL_FALSE, 
                            attrib.m_offset);
                    }
                    glVertexAttribBinding(attrib.m_attrib, attrib.m_binding_index);
                    spdlog::debug("For '{}' binding attribute {} to {}", attrib.m_name, attrib.m_attrib, attrib.m_binding_index);
                    glVertexBindingDivisor(attrib.m_binding_index, attrib.m_divisor);
                    spdlog::debug("For '{}' setting binding index {} divisor to {}", attrib.m_name, attrib.m_binding_index, attrib.m_divisor);
                    glBindVertexBuffer(attrib.m_binding_index, buff, 0, fmt.m_stride);
                    spdlog::debug("For '{}' binding VBO {} to binding index {} with stride {}", attrib.m_name, buff, attrib.m_binding_index, fmt.m_stride);
                }
                //glBindBuffer(GL_ARRAY_BUFFER, 0);
            } else {
                // direct state access, but no seperate attribute binding. *or*
                // no direct state access and no seperate attribute binding.
                glBindBuffer(GL_ARRAY_BUFFER, buff);
                for(auto& attrib : fmt.m_vformats) {
                    GLenum atype = data_format_to_gl(attrib.m_type);
                    glEnableVertexAttribArray(attrib.m_attrib);
                    if(attrib.m_conversion == vertex_format_conversion::integer) {
                        glVertexAttribIPointer(attrib.m_attrib, 
                            (atype == GL_BGRA) ? atype : attrib.m_count, 
                            (atype == GL_BGRA) ? GL_UNSIGNED_BYTE : atype, 
                            fmt.m_stride,
                            reinterpret_cast<const void*>(attrib.m_offset));
                    } else {
                        glVertexAttribPointer(attrib.m_attrib, 
                            (atype == GL_BGRA) ? atype : attrib.m_count, 
                            (atype == GL_BGRA) ? GL_UNSIGNED_BYTE : atype, 
                            attrib.m_conversion == vertex_format_conversion::float_range ? GL_TRUE : GL_FALSE, 
                            fmt.m_stride,
                            reinterpret_cast<const void*>(attrib.m_offset));
                    }
                    // glVertexAttribDivisor(attrib.m_attrib, attrib.m_divisor);
                }
                //glBindBuffer(GL_ARRAY_BUFFER, 0);
            }
        }
        return true;
    }
};

vertex_object vertex_object::create(std::string_view pipeline)
{
    if(pipeline == "opengl") {
        auto impl = std::unique_ptr<gl_vertex_object_impl>(new gl_vertex_object_impl);
        return vertex_object(std::move(impl));
    } else {
        spdlog::critical("Unrecognised graphics pipeline given {}.", pipeline);
        throw std::runtime_error("");
    }
}

vertex_object::vertex_object(std::unique_ptr<vertex_object_impl> impl)
    : m_pimpl(std::move(impl))
{
}

vertex_object::~vertex_object()
{
}

void vertex_object::bind() const
{
    m_pimpl->bind();
}

void vertex_object::draw(size_t instance_count) const
{
    m_pimpl->draw(m_indexed, instance_count);
}

bool vertex_object::build(bool indexed, data_format dfmt, size_t index_size)
{
    m_indexed = indexed;

    // No format data is an error.
    if(m_fmts.empty()) {
        spdlog::critical("No formats specified for vertex object.");
        throw std::runtime_error("");
    }

    size_t index_size_bytes = 0;

    if(m_indexed) {
        // Data format not unsigned 8, 16 or 32-bit is an error.
        switch(dfmt) {
            case data_format::UINT8:
                index_size_bytes = index_size * sizeof(uint8_t);
                break;
            case data_format::UINT16:
                index_size_bytes = index_size * sizeof(uint16_t);
                break;
            case data_format::UINT32:
                index_size_bytes = index_size * sizeof(uint32_t);
                break;
            default:
                spdlog::critical("Data format must be unsigned char, short or integer.");
                throw std::runtime_error("");
        }
    }
    m_index_data_format = dfmt;
    m_index_size = index_size;

    return m_pimpl->build(m_indexed, m_index_data_format, index_size_bytes, m_fmts);
}

void vertex_object::update(update_type type, size_t index, const void *buffer, size_t count, size_t length)
{
    if(type == update_type::vertex && index >= m_fmts.size()) {
        spdlog::critical("Index {} exceeds maximum vertex index {}", index, m_fmts.size());
        throw std::runtime_error("");
    }

    if(type != update_type::vertex && type != update_type::index) {
        spdlog::critical("Neither vertex or index was given for the update type: {}", static_cast<unsigned>(type));
        throw std::runtime_error("");
    }        
    m_pimpl->update(type, index, buffer, count, length);
}

void vertex_object::set_primitive(primitive prim)
{
    m_pimpl->set_primitive(prim);
}


vertex_format::vertex_format(std::string_view name, int attrib, int count, data_format type, int offset)
    : m_name(name)
    , m_attrib(attrib)
    , m_count(count)
    , m_type(type)
    , m_conversion(vertex_format_conversion::float_direct)
    , m_offset(offset)
    , m_binding_index(attrib)
{
    if(!(type == data_format::FLOAT16 || type == data_format::FLOAT32 || type == data_format::FIXED16 || type == data_format::MAT4)) {
        spdlog::critical("Non-supported floating type specified without normalisation.");
        throw std::runtime_error("");
    }
}

vertex_format::vertex_format(std::string_view name, int attrib, int count, data_format type, vertex_format_conversion conversion, int offset)
    : m_name(name)
    , m_attrib(attrib)
    , m_count(count)
    , m_type(type)
    , m_conversion(conversion)
    , m_offset(offset)
    , m_binding_index(attrib)
{
    if(m_conversion == vertex_format_conversion::integer) {
        // direct integer use only supported for certain types.
        if(!(type == data_format::INT8 
            || type == data_format::UINT8 
            || type == data_format::INT16 
            || type == data_format::UINT16
            || type == data_format::INT32
            || type == data_format::UINT32)) {
            spdlog::critical("integer non-normalisation only supported for integer verticies.");
            throw std::runtime_error("");
        }
    }
}

vertex_specifier::vertex_specifier(size_t stride, const vertex_format_list_t& fmts, size_t elements)
    : m_stride(stride)
    , m_elements(elements)
    , m_vformats(fmts)
{
}

}
