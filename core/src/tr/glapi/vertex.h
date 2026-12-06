#pragma once

#include <spdlog/spdlog.h>
#include <glad/gl.h>

#include "tr_vertex.h"

#include "core_util.h"

namespace tr::gl {
    struct vertex_object_impl : public vertex_object::impl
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
        size_t m_index_allocated_size{ 0 };

        /// @brief If the vertex buffers have been populated with data.
        bool m_buffers_populated{ false };

        /// @brief Track the currently allocated GPU buffer sizes to detect when reallocation is needed.
        std::vector<size_t> m_allocated_sizes{ };

        /// @brief If the index buffer has been modified since the last draw call.
        bool m_index_dirty{ true };
        /// @brief If the vertex buffers have been modified since the last draw call.
        std::vector<vertex_update> m_vertex_dirty{ };

        vertex_object_impl()
        {
            if (GLAD_GL_ARB_direct_state_access)
                spdlog::info("Direct state access support enabled.");
            if (GLAD_GL_ARB_vertex_attrib_binding)
                spdlog::info("Vertex attribute binding support enabled.");
            if (GLAD_GL_ARB_buffer_storage)
                spdlog::info("Buffer storage support enabled.");
        }
        ~vertex_object_impl() override
        {
            if (m_ibo != 0)
                glDeleteBuffers(1, &m_ibo);
            if (!m_vbo.empty())
                glDeleteBuffers(static_cast<GLsizei>(m_vbo.size()), m_vbo.data());
            if (m_vao != 0)
                glDeleteVertexArrays(1, &m_vao);
        }

        // Abstract write structured data to the vertex buffer.
        void update(vertex_object::update_type type, size_t index, const void* buffer, size_t count, size_t length) override
        {
            if (type == vertex_object::update_type::vertex) {
                if (index >= m_vertex_buffers.size())
                    log_throw("Vertex buffer index {} out of range ({})", index, m_vertex_buffers.size());
                const size_t new_size = length * count;
                if (index < m_allocated_sizes.size() && m_allocated_sizes[index] == new_size && new_size > 0)
                    m_vertex_dirty[index] = vertex_update::dirty;
                else
                    m_vertex_dirty[index] = vertex_update::rebuild;
                m_vertex_buffers[index].assign(static_cast<const uint8_t*>(buffer), static_cast<const uint8_t*>(buffer) + new_size);
            } else if (type == vertex_object::update_type::index) {
                const size_t new_size = length * count;
                m_index_dirty = true;
                m_index_buffer.assign(static_cast<const uint8_t*>(buffer), static_cast<const uint8_t*>(buffer) + new_size);
                m_indicies = index;
            } else {
                log_throw("Unknown update type specified: {}", static_cast<unsigned>(type));
            }
        }

        void setPrimitive(primitive prim) override
        {
            m_primitive = primitive_to_gl(prim);
        }

        void bind() const override
        {
            glBindVertexArray(m_vao);
        }

        void draw(bool indexed, size_t instance_count, size_t vtx_count, size_t offset) override
        {
            GLint currentVao = 0;
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &currentVao);
            if (static_cast<unsigned>(currentVao) != m_vao)
                log_throw("VAO must be bound before draw call.");

            // Validate that the vertex buffers have been populated before first draw.
            if (!m_buffers_populated) {
                m_buffers_populated = true;
                for (size_t n = 0; n < m_vertex_buffers.size(); ++n) {
                    if (m_vertex_buffers[n].empty())
                        log_throw("Vertex buffer {} is empty, cannot draw.", n);
                    if (m_vertex_dirty[n] == vertex_update::none)
                        m_buffers_populated = false;
                    m_vertex_dirty[n] = vertex_update::rebuild;
                }
                if (!m_buffers_populated)
                    log_throw("Vertex buffers have not been populated, cannot draw.");
            }

            // Upload modified vertex buffers.
            for (size_t n = 0; n < m_vertex_buffers.size(); ++n) {
                if (m_vertex_dirty[n] == vertex_update::none)
                    continue;
                if (GLAD_GL_ARB_direct_state_access) {
                    if (m_vertex_dirty[n] == vertex_update::rebuild) {
                        glNamedBufferData(m_vbo[n], static_cast<GLsizeiptr>(m_vertex_buffers[n].size()), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
                        m_allocated_sizes[n] = m_vertex_buffers[n].size();
                    } else {
                        glNamedBufferSubData(m_vbo[n], 0, static_cast<GLsizeiptr>(m_vertex_buffers[n].size()), m_vertex_buffers[n].data());
                    }
                } else {
                    glBindBuffer(GL_ARRAY_BUFFER, m_vbo[n]);
                    if (m_vertex_dirty[n] == vertex_update::rebuild) {
                        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_vertex_buffers[n].size()), m_vertex_buffers[n].data(), GL_DYNAMIC_DRAW);
                        m_allocated_sizes[n] = m_vertex_buffers[n].size();
                    } else {
                        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(m_vertex_buffers[n].size()), m_vertex_buffers[n].data());
                    }
                }
                m_vertex_dirty[n] = vertex_update::none;
            }

            // Upload modified index buffer.
            if (indexed && m_index_dirty) {
                const bool needsRealloc = (m_index_allocated_size != m_index_buffer.size() || m_index_allocated_size == 0);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
                if (GLAD_GL_ARB_direct_state_access) {
                    if (needsRealloc) {
                        glNamedBufferData(m_ibo, static_cast<GLsizeiptr>(m_index_buffer.size()), m_index_buffer.data(), GL_DYNAMIC_DRAW);
                        m_index_allocated_size = m_index_buffer.size();
                    } else {
                        glNamedBufferSubData(m_ibo, 0, static_cast<GLsizeiptr>(m_index_buffer.size()), m_index_buffer.data());
                    }
                } else {
                    if (needsRealloc) {
                        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_index_buffer.size()), m_index_buffer.data(), GL_DYNAMIC_DRAW);
                        m_index_allocated_size = m_index_buffer.size();
                    } else {
                        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(m_index_buffer.size()), m_index_buffer.data());
                    }
                }
                m_index_dirty = false;
            }

            if (instance_count > 0) {
                if (indexed)
                    glDrawElementsInstanced(m_primitive, static_cast<GLsizei>(m_indicies), m_index_format, nullptr, static_cast<GLsizei>(instance_count));
                else
                    glDrawArraysInstanced(m_primitive, static_cast<GLint>(offset), static_cast<GLsizei>(vtx_count), static_cast<GLsizei>(instance_count));
            } else {
                if (indexed)
                    glDrawElements(m_primitive, static_cast<GLsizei>(m_indicies), m_index_format, nullptr);
                else
                    glDrawArrays(m_primitive, static_cast<GLint>(offset), static_cast<GLsizei>(vtx_count));
            }
        }

        bool build(bool indexed, data_format index_data_format, size_t index_size_bytes, const std::vector<vertex_specifier>& fmts) override
        {
            m_index_format = data_format_to_gl(index_data_format);

            // Always allocate one VBO per vertex specifier.
            m_vertex_buffers.resize(fmts.size());
            m_vertex_dirty.assign(fmts.size(), vertex_update::none);
            m_vbo.resize(fmts.size(), 0);
            m_allocated_sizes.assign(fmts.size(), 0);
            if (GLAD_GL_ARB_direct_state_access)
                glCreateBuffers(static_cast<GLsizei>(fmts.size()), m_vbo.data());
            else
                glGenBuffers(static_cast<GLsizei>(fmts.size()), m_vbo.data());

            // Create a Vertex Array
            if (GLAD_GL_ARB_direct_state_access)
                glCreateVertexArrays(1, &m_vao);
            else
                glGenVertexArrays(1, &m_vao);
            glBindVertexArray(m_vao);

            if (indexed) {
                if (GLAD_GL_ARB_direct_state_access) {
                    glCreateBuffers(1, &m_ibo);
                    glVertexArrayElementBuffer(m_vao, m_ibo);
                } else {
                    glGenBuffers(1, &m_ibo);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
                }

                if (index_size_bytes > 0)
                    m_index_buffer.resize(index_size_bytes);
            }

            for (auto [fmt, buff, vbuffer] : std::views::zip(fmts, m_vbo, m_vertex_buffers)) {
                m_stride.emplace_back(fmt.m_stride);
                if (fmt.m_elements != 0)
                    vbuffer.resize(fmt.m_elements * fmt.m_stride);

                glBindBuffer(GL_ARRAY_BUFFER, buff);

                if (GLAD_GL_ARB_direct_state_access && GLAD_GL_ARB_vertex_attrib_binding) {
                    for (auto& attrib : fmt.m_vformats) {
                        GLenum atype = data_format_to_gl(attrib.m_type);
                        const size_t iterations = (attrib.m_type == data_format::MAT4) ? 4 : 1;
                        for (size_t n = 0; n != iterations; ++n) {
                            glEnableVertexArrayAttrib(m_vao, attrib.m_attrib + n);
                            if (attrib.m_conversion == vertex_format_conversion::integer) {
                                glVertexArrayAttribIFormat(m_vao,
                                    attrib.m_attrib + n,
                                    attrib.m_count,
                                    atype,
                                    attrib.m_offset + n * sizeof(float) * 4);
                            } else {
                                glVertexArrayAttribFormat(m_vao,
                                    attrib.m_attrib + n,
                                    (attrib.m_type == data_format::MAT4) ? 4 : attrib.m_count,
                                    atype,
                                    attrib.m_conversion == vertex_format_conversion::float_range ? GL_TRUE : GL_FALSE,
                                    attrib.m_offset + n * sizeof(float) * 4);
                            }
                            glVertexArrayAttribBinding(m_vao, attrib.m_attrib + n, attrib.m_binding_index + n);
                            glVertexArrayVertexBuffer(m_vao, attrib.m_binding_index + n, buff, 0, fmt.m_stride);
                            glVertexArrayBindingDivisor(m_vao, attrib.m_binding_index + n, attrib.m_divisor);
                        }
                    }
                } else if (GLAD_GL_ARB_vertex_attrib_binding) {
                    for (auto& attrib : fmt.m_vformats) {
                        GLenum atype = data_format_to_gl(attrib.m_type);
                        const size_t iterations = (attrib.m_type == data_format::MAT4) ? 4 : 1;
                        for (size_t n = 0; n != iterations; ++n) {
                            glEnableVertexAttribArray(attrib.m_attrib + n);
                            if (attrib.m_conversion == vertex_format_conversion::integer) {
                                glVertexAttribIFormat(attrib.m_attrib + n,
                                    attrib.m_count,
                                    atype,
                                    attrib.m_offset + n * sizeof(float) * 4);
                            } else {
                                glVertexAttribFormat(attrib.m_attrib + n,
                                    (attrib.m_type == data_format::MAT4) ? 4 : attrib.m_count,
                                    atype,
                                    attrib.m_conversion == vertex_format_conversion::float_range ? GL_TRUE : GL_FALSE,
                                    attrib.m_offset + n * sizeof(float) * 4);
                            }
                            glVertexAttribBinding(attrib.m_attrib + n, attrib.m_binding_index + n);
                            glVertexBindingDivisor(attrib.m_binding_index + n, attrib.m_divisor);
                            glBindVertexBuffer(attrib.m_binding_index + n, buff, 0, fmt.m_stride);
                        }
                    }
                } else {
                    glBindBuffer(GL_ARRAY_BUFFER, buff);
                    for (auto& attrib : fmt.m_vformats) {
                        GLenum atype = data_format_to_gl(attrib.m_type);
                        const size_t iterations = (attrib.m_type == data_format::MAT4) ? 4 : 1;
                        for (size_t n = 0; n != iterations; ++n) {
                            glEnableVertexAttribArray(attrib.m_attrib + n);
                            if (attrib.m_conversion == vertex_format_conversion::integer) {
                                glVertexAttribIPointer(attrib.m_attrib + n,
                                    (atype == GL_BGRA) ? atype : attrib.m_count,
                                    (atype == GL_BGRA) ? GL_UNSIGNED_BYTE : atype,
                                    fmt.m_stride,
                                    reinterpret_cast<const void*>(attrib.m_offset + n * sizeof(float) * 4));
                            } else {
                                glVertexAttribPointer(attrib.m_attrib + n,
                                    (attrib.m_type == data_format::MAT4) ? 4 : ((atype == GL_BGRA) ? atype : attrib.m_count),
                                    (atype == GL_BGRA) ? GL_UNSIGNED_BYTE : atype,
                                    attrib.m_conversion == vertex_format_conversion::float_range ? GL_TRUE : GL_FALSE,
                                    fmt.m_stride,
                                    reinterpret_cast<const void*>(attrib.m_offset + n * sizeof(float) * 4));
                            }
                            glVertexAttribDivisor(attrib.m_attrib + n, attrib.m_divisor);
                        }
                    }
                }
            }
            return true;
        }

        void* writeable(size_t index, size_t offset, size_t length) override
        {
            if(index >= m_vertex_buffers.size()) {
                log_throw("Index {} exceeds maximum vertex index {}", index, m_vertex_buffers.size());
            }
            if(offset + length > m_vertex_buffers[index].size()) {
                log_throw("Offset {} and length {} exceeds vertex buffer size {}", offset, length, m_vertex_buffers[index].size());
            }
            if(m_vertex_dirty[index] != vertex_update::rebuild) {
                m_vertex_dirty[index] = vertex_update::dirty;
            }
            return m_vertex_buffers[index].data() + offset;
        }

        void reserve(size_t index, size_t count) override
        {
            if(index >= m_vertex_buffers.size()) {
                log_throw("Index {} exceeds maximum vertex index {}", index, m_vertex_buffers.size());
            }

            if(m_vertex_buffers[index].size() != count) {
                m_vertex_buffers[index].resize(count);
                m_vertex_dirty[index] = vertex_update::rebuild;
            }
        }
    };

} // namespace tr::gl