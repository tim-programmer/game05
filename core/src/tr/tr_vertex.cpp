#include <ranges>

#include <spdlog/spdlog.h>

#include "tr_vertex.h"
#include "core_util.h"

namespace tr {
    bool vertex_object::build(bool indexed, data_format dfmt, size_t index_size)
    {
        m_indexed = indexed;

        // No format data is an error.
        if(m_fmts.empty()) {
            log_throw("No formats specified for vertex object.");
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
                    log_throw("Data format must be unsigned char, short or integer.");
            }
        }
        m_index_data_format = dfmt;
        m_index_size = index_size;

        return m_pimpl->build(m_indexed, m_index_data_format, index_size_bytes, m_fmts);
    }

    void vertex_object::update(update_type type, size_t index, const void *buffer, size_t count, size_t length)
    {
        if(type == update_type::vertex && index >= m_fmts.size()) {
            log_throw("Index {} exceeds maximum vertex index {}", index, m_fmts.size());
        }

        if(type != update_type::vertex && type != update_type::index) {
            log_throw("Neither vertex or index was given for the update type: {}", static_cast<unsigned>(type));
        }        
        m_pimpl->update(type, index, buffer, count, length);
    }

    void vertex_object::reserve(size_t index, size_t count)
    { 
        if(index >= m_fmts.size()) {
            log_throw("Index {} exceeds maximum vertex index {}", index, m_fmts.size());
        }
        if(m_fmts[index].m_stride == 0) {
            log_throw("Vertex format stride is zero, cannot reserve space.");
        }
        m_pimpl->reserve(index, count * m_fmts[index].m_stride);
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
            log_throw("Non-supported floating type specified without normalisation.");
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
                log_throw("integer non-normalisation only supported for integer verticies.");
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