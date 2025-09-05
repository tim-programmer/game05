#include <ranges>

#include <spdlog/spdlog.h>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "tr_pipeline_factory.h"
#include "tr_shader.h"
#include "tr_uniform.h"
#include "resource.h"

namespace tr {

    using json = nlohmann::json;

    namespace {

        // unsigned gl_uniform_size(GLenum type)
        // {
        //     switch(type) {
        //         case GL_FLOAT:                  return sizeof(float);
        //         case GL_FLOAT_VEC2:             return sizeof(glm::vec2);
        //         case GL_FLOAT_VEC3:             return sizeof(glm::vec3);
        //         case GL_FLOAT_VEC4:             return sizeof(glm::vec4);
        //         case GL_DOUBLE:                 return sizeof(double);
        //         case GL_DOUBLE_VEC2:            return sizeof(glm::dvec2);
        //         case GL_DOUBLE_VEC3:            return sizeof(glm::dvec3);
        //         case GL_DOUBLE_VEC4:            return sizeof(glm::dvec4);
        //         case GL_INT:                    return sizeof(glm::i32vec1);
        //         case GL_INT_VEC2:               return sizeof(glm::i32vec2);
        //         case GL_INT_VEC3:               return sizeof(glm::i32vec3);
        //         case GL_INT_VEC4:               return sizeof(glm::i32vec4);
        //         case GL_UNSIGNED_INT:           return sizeof(glm::u32vec1);
        //         case GL_UNSIGNED_INT_VEC2:      return sizeof(glm::u32vec2);
        //         case GL_UNSIGNED_INT_VEC3:      return sizeof(glm::u32vec3);
        //         case GL_UNSIGNED_INT_VEC4:      return sizeof(glm::u32vec4);
        //         case GL_BOOL:                   return sizeof(glm::bvec1);
        //         case GL_BOOL_VEC2:              return sizeof(glm::bvec2);
        //         case GL_BOOL_VEC3:              return sizeof(glm::bvec3);
        //         case GL_BOOL_VEC4:              return sizeof(glm::bvec4);
        //         case GL_FLOAT_MAT2:             return sizeof(glm::mat2);
        //         case GL_FLOAT_MAT3:             return sizeof(glm::mat3);
        //         case GL_FLOAT_MAT4:             return sizeof(glm::mat4);
        //         case GL_FLOAT_MAT2x3:           return sizeof(glm::mat2x3);
        //         case GL_FLOAT_MAT2x4:           return sizeof(glm::mat2x4);
        //         case GL_FLOAT_MAT3x2:           return sizeof(glm::mat3x2);
        //         case GL_FLOAT_MAT3x4:           return sizeof(glm::mat3x4);
        //         case GL_FLOAT_MAT4x2:           return sizeof(glm::mat4x2);
        //         case GL_FLOAT_MAT4x3:           return sizeof(glm::mat4x3);
        //         case GL_DOUBLE_MAT2:            return sizeof(glm::dmat2);
        //         case GL_DOUBLE_MAT3:            return sizeof(glm::dmat3);
        //         case GL_DOUBLE_MAT4:            return sizeof(glm::dmat4);
        //         case GL_DOUBLE_MAT2x3:          return sizeof(glm::dmat2x3);
        //         case GL_DOUBLE_MAT2x4:          return sizeof(glm::dmat2x4);
        //         case GL_DOUBLE_MAT3x2:          return sizeof(glm::dmat3x2);
        //         case GL_DOUBLE_MAT3x4:          return sizeof(glm::dmat3x4);
        //         case GL_DOUBLE_MAT4x2:          return sizeof(glm::dmat4x2);
        //         case GL_DOUBLE_MAT4x3:          return sizeof(glm::dmat4x3);
        //         case GL_SAMPLER_1D:
        //         case GL_SAMPLER_2D:
        //         case GL_SAMPLER_3D:
        //         case GL_SAMPLER_CUBE:
        //         case GL_SAMPLER_1D_SHADOW:
        //         case GL_SAMPLER_2D_SHADOW:
        //         case GL_SAMPLER_1D_ARRAY:
        //         case GL_SAMPLER_2D_ARRAY:
        //         case GL_SAMPLER_1D_ARRAY_SHADOW:
        //         case GL_SAMPLER_2D_ARRAY_SHADOW:
        //         case GL_SAMPLER_2D_MULTISAMPLE:
        //         case GL_SAMPLER_2D_MULTISAMPLE_ARRAY:
        //         case GL_SAMPLER_CUBE_SHADOW:
        //         case GL_SAMPLER_BUFFER:
        //         case GL_SAMPLER_2D_RECT:
        //         case GL_SAMPLER_2D_RECT_SHADOW:
        //         case GL_INT_SAMPLER_1D:
        //         case GL_INT_SAMPLER_2D:
        //         case GL_INT_SAMPLER_3D:
        //         case GL_INT_SAMPLER_CUBE:
        //         case GL_INT_SAMPLER_1D_ARRAY:
        //         case GL_INT_SAMPLER_2D_ARRAY:
        //         case GL_INT_SAMPLER_2D_MULTISAMPLE:
        //         case GL_INT_SAMPLER_2D_MULTISAMPLE_ARRAY:
        //         case GL_INT_SAMPLER_BUFFER:
        //         case GL_INT_SAMPLER_2D_RECT:
        //         case GL_UNSIGNED_INT_SAMPLER_1D:
        //         case GL_UNSIGNED_INT_SAMPLER_2D:
        //         case GL_UNSIGNED_INT_SAMPLER_3D:
        //         case GL_UNSIGNED_INT_SAMPLER_CUBE:
        //         case GL_UNSIGNED_INT_SAMPLER_1D_ARRAY:
        //         case GL_UNSIGNED_INT_SAMPLER_2D_ARRAY:
        //         case GL_UNSIGNED_INT_SAMPLER_2D_MULTISAMPLE:
        //         case GL_UNSIGNED_INT_SAMPLER_2D_MULTISAMPLE_ARRAY:
        //         case GL_UNSIGNED_INT_SAMPLER_BUFFER:
        //         case GL_UNSIGNED_INT_SAMPLER_2D_RECT:
        //         case GL_IMAGE_1D:
        //         case GL_IMAGE_2D:
        //         case GL_IMAGE_3D:
        //         case GL_IMAGE_2D_RECT:
        //         case GL_IMAGE_CUBE:
        //         case GL_IMAGE_BUFFER:
        //         case GL_IMAGE_1D_ARRAY:
        //         case GL_IMAGE_2D_ARRAY:
        //         case GL_IMAGE_2D_MULTISAMPLE:
        //         case GL_IMAGE_2D_MULTISAMPLE_ARRAY:
        //         case GL_INT_IMAGE_1D:
        //         case GL_INT_IMAGE_2D:
        //         case GL_INT_IMAGE_3D:
        //         case GL_INT_IMAGE_2D_RECT:
        //         case GL_INT_IMAGE_CUBE:
        //         case GL_INT_IMAGE_BUFFER:
        //         case GL_INT_IMAGE_1D_ARRAY:
        //         case GL_INT_IMAGE_2D_ARRAY:
        //         case GL_INT_IMAGE_2D_MULTISAMPLE:
        //         case GL_INT_IMAGE_2D_MULTISAMPLE_ARRAY:
        //         case GL_UNSIGNED_INT_IMAGE_1D:
        //         case GL_UNSIGNED_INT_IMAGE_2D:
        //         case GL_UNSIGNED_INT_IMAGE_3D:
        //         case GL_UNSIGNED_INT_IMAGE_2D_RECT:
        //         case GL_UNSIGNED_INT_IMAGE_CUBE:
        //         case GL_UNSIGNED_INT_IMAGE_BUFFER:
        //         case GL_UNSIGNED_INT_IMAGE_1D_ARRAY:
        //         case GL_UNSIGNED_INT_IMAGE_2D_ARRAY:
        //         case GL_UNSIGNED_INT_IMAGE_2D_MULTISAMPLE:
        //         case GL_UNSIGNED_INT_IMAGE_2D_MULTISAMPLE_ARRAY:
        //         case GL_UNSIGNED_INT_ATOMIC_COUNTER:
        //         default:
        //             spdlog::critical("fixme");
        //             std::exit(1);
        //     }
        //     return 0;
        // }

        struct gl_shader final
        {
            gl_shader() = delete;
            virtual ~gl_shader() { glDeleteShader(index_); }
            explicit gl_shader(std::string_view shader_name, const std::string& shader, unsigned type);
            /// @brief Construct a shader from a binary blob.
            explicit gl_shader(std::string_view shader_name, const std::vector<uint8_t>& shader, unsigned type);    
            unsigned index_ = 0;
            /// @brief Default entry point for shaders, can be overridden.
            std::string entry_point_ = "main";
        };

        using shader_ptr = std::shared_ptr<gl_shader>;

        shader_ptr gl_shader_factory(std::string_view shader_name, const std::string& content, std::string_view type)
        {
            if(content.empty() || content.size() == 0) {
                spdlog::critical("No shader source found for \"{}\"", shader_name);
                std::exit(1);
            }

            if(type == "vertex" || type == "vert" || type == "v") {
                return std::make_shared<gl_shader>(shader_name, content, GL_VERTEX_SHADER);
            } else if(type == "fragment" || type == "frag" || type == "f") {
                return std::make_shared<gl_shader>(shader_name, content, GL_FRAGMENT_SHADER);
            } else if(type == "geometry" || type == "geo" || type == "g") {
                return std::make_shared<gl_shader>(shader_name, content, GL_GEOMETRY_SHADER);
            } else if(type == "compute" || type == "comp" || type == "c") {
                return std::make_shared<gl_shader>(shader_name, content, GL_COMPUTE_SHADER);
            } else if(type == "tesselsation_evaluation" || type == "tess_eval" || type == "evaluation" || type == "eval") {
                return std::make_shared<gl_shader>(shader_name, content, GL_TESS_EVALUATION_SHADER);
            } else if(type == "tesselsation_control" || type == "tess_ctrl" || type == "control" || type == "ctrl") {
                return std::make_shared<gl_shader>(shader_name, content, GL_TESS_CONTROL_SHADER);
            }
            return nullptr;
        }

        shader_ptr gl_binary_shader_factory(std::string_view shader_name, const std::vector<uint8_t>& content, std::string_view type)
        {
            if(content.empty() || content.size() == 0) {
                spdlog::critical("No shader binary data found for \"{}\"", shader_name);
                std::exit(1);
            }

            if(type == "vertex" || type == "vert" || type == "v") {
                return std::make_shared<gl_shader>(shader_name, content, GL_VERTEX_SHADER);
            } else if(type == "fragment" || type == "frag" || type == "f") {
                return std::make_shared<gl_shader>(shader_name, content, GL_FRAGMENT_SHADER);
            } else if(type == "geometry" || type == "geo" || type == "g") {
                return std::make_shared<gl_shader>(shader_name, content, GL_GEOMETRY_SHADER);
            } else if(type == "compute" || type == "comp" || type == "c") {
                return std::make_shared<gl_shader>(shader_name, content, GL_COMPUTE_SHADER);
            } else if(type == "tesselsation_evaluation" || type == "tess_eval" || type == "evaluation" || type == "eval") {
                return std::make_shared<gl_shader>(shader_name, content, GL_TESS_EVALUATION_SHADER);
            } else if(type == "tesselsation_control" || type == "tess_ctrl" || type == "control" || type == "ctrl") {
                return std::make_shared<gl_shader>(shader_name, content, GL_TESS_CONTROL_SHADER);
            }
            return nullptr;
        }

    }

    struct shader_object_impl
    {
        shader_object_impl() = default;
        virtual ~shader_object_impl() = default;
        virtual std::vector<shader_ptr> parse(std::string_view program_name, const nlohmann::json& cfg) = 0;
        virtual void link(std::string_view name, const std::vector<shader_ptr>& shader_list) = 0;
        virtual void apply() const = 0;
        virtual void bind_texture(const std::vector<std::string>& bindname, const texture_object& texobj) const = 0;
        virtual void set_uniform(std::any id, const std::any& uniform, size_t length) const = 0;
        virtual std::any get_uniform_id(std::string_view name) const = 0;
    };

    struct gl_shader_object_impl final : public shader_object_impl
    {
        gl_shader_object_impl() = default;
        virtual ~gl_shader_object_impl() 
        { 
            spdlog::debug("Last use of shader program {}. Deleting shader.", m_program);
            glDeleteProgram(m_program); 
        }
        
        std::vector<shader_ptr> parse(std::string_view program_name, const nlohmann::json& cfg) override
        {
            std::vector<shader_ptr> shader_component_list;

            for(const auto& shader : cfg) {
                if(!shader.is_object()) {
                    spdlog::critical("Expected shader to be an object, was {}.", shader.type_name());
                    std::exit(1);
                }

                const std::string shader_type{ shader["type"].get<std::string>() };
                const std::string shader_name = std::string(program_name)  + ":" + shader_type;

                shader_ptr shd = nullptr;

                if(shader.contains("entry_point")) {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"                    
                    shd->entry_point_ = shader["entry_point"].get<std::string>();
                    spdlog::debug("Setting entry point for shader \"{}\" to \"{}\"", shader_name, shd->entry_point_);
#pragma GCC diagnostic pop
                }

                if(shader.contains("file")) {
                    const std::string filename{ shader["file"].get<std::string>() };

                    const bool is_binary_shader = filename.contains(".spv") ? true : false;

                    if(is_binary_shader) {
                        shd = gl_binary_shader_factory(shader_name, resource::load_binary(filename), shader_type);
                    } else {
                        shd = gl_shader_factory(shader_name, resource::load(filename), shader_type);
                    }

                    if(!shd) {
                        spdlog::critical("Unable to convert shader type ({}) to a shader.", shader_type);
                        std::exit(1);
                    }
                } else if(shader.contains("shader")) {
                    shd = gl_shader_factory(shader_name, shader["shader"].get<std::string>(), shader_type);
                } else {
                    spdlog::critical("Expected shader to specify \"file\" and \"type\" fields.");
                    std::exit(1);
                }

                shader_component_list.emplace_back(shd);
            }
            return shader_component_list;
        }

        void link(std::string_view name, const std::vector<shader_ptr>& shader_list) override
        {
            m_program = glCreateProgram();
            for(auto& shader : shader_list) {
                glAttachShader(m_program, shader->index_);
            }

            glLinkProgram(m_program);
            GLint success = 0;
            glGetProgramiv(m_program, GL_LINK_STATUS, &success);
            if(!success) {
                GLint log_length;
                glGetProgramiv(m_program, GL_INFO_LOG_LENGTH, &log_length);
                std::vector<char> log;
                log.resize(log_length);
                glGetProgramInfoLog(m_program, log_length, NULL, log.data());
                spdlog::critical("Shader program linking of \"{}\" failed.\n{}", name, std::string{ log.begin(), log.end() });
                std::exit(1);
            }

            glValidateProgram(m_program);

            // Get a list of uniforms for the shader.
            GLint count = 0;
            glGetProgramiv(m_program, GL_ACTIVE_UNIFORMS, &count);
            GLsizei max_length = 0;
            glGetProgramiv(m_program, GL_ACTIVE_UNIFORM_MAX_LENGTH, &max_length);
            for(GLint n = 0; n != count; ++n) {
                std::vector<char> buffer;
                buffer.resize(max_length);
                GLsizei length = 0;
                GLsizei size = 0;
                GLenum type = GL_NONE;
                glGetActiveUniform(m_program, (GLuint) n, max_length, &length, &size, &type, buffer.data());
                GLenum err = GL_NO_ERROR;
                if(length <= 0 || (err = glGetError()) != GL_NO_ERROR) {
                    spdlog::critical("Error getting uniform information. {}", static_cast<int>(err));
                    std::exit(1);
                }
                const std::string uniform_name(buffer.data(), length);
                GLint location = glGetUniformLocation(m_program, uniform_name.c_str());
                m_uniform_info[uniform_name] = gl_uniform_info(uniform_name, location, size, type);
                spdlog::debug("Uniform({}): {} {} {} {}", name, uniform_name, static_cast<unsigned>(location), static_cast<unsigned>(size), static_cast<unsigned>(type));
            }

            // Always detach shaders after a successful link.
            for(auto& shader : shader_list) {
                glDetachShader(m_program, shader->index_);
            }
        }

        void apply() const override
        {
            glUseProgram(m_program);
        }

        void bind_texture(const std::vector<std::string>& bindnames, const texture_object& texobj) const override
        {
            auto any_bp = texobj.bindpoint();
            if(any_bp.has_value()) {
                auto bp_list = std::any_cast<std::vector<unsigned>>(any_bp);
                if(bp_list.size() != bindnames.size()) {
                    spdlog::warn("Size of texture uniform list from shader not consistent with bind lists. {} != {}", bp_list.size(), bindnames.size());
                }
                
                for(auto [bp, bind] : std::views::zip(bp_list, bindnames)) {
                    if(m_uniform_info.contains(bind)) {
                        glUniform1i(m_uniform_info.at(bind).location, bp);
                    } else {
                        spdlog::warn("No uniform with name '{}' was found to bind a texture to.", bind);
                    }
                }
            } else {
                spdlog::critical("texture object id list was non-existant.");
                std::exit(1);
            }
        }

        std::any get_uniform_id(std::string_view name) const override
        {
            auto it = m_uniform_info.find(std::string(name));
            if(it == m_uniform_info.end()) {
                spdlog::critical("uniform name {} not found in shader.", name);
                std::exit(1);
            }
            return it->second;
        }

        void set_uniform(std::any id, const std::any& uniform, size_t length) const override
        {
            gl_uniform_info info;

            if(id.type() == typeid(std::string)) {
                std::string name{ std::any_cast<std::string>(id) };
                auto it = m_uniform_info.find(name);
                if(it == m_uniform_info.end()) {
                    spdlog::critical("uniform name {} not found in shader.", name);
                    std::exit(1);
                }
                info = std::any_cast<gl_uniform_info>(it->second);
            } else {
                info = std::any_cast<gl_uniform_info>(id);
            }

            (void) length;
            //const size_t computed_size = gl_uniform_size(info.type) * info.size;
            //spdlog::info("Uniform({}) computed_size = {}, passed in size = {}", info.name, computed_size, length);

            switch(info.type) {
                case GL_FLOAT:
                    glUniform1fv(info.location, info.size, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_VEC2:
                    glUniform2fv(info.location, info.size, glm::value_ptr(std::any_cast<glm::vec2>(uniform)));
                    break;
                case GL_FLOAT_VEC3:
                    glUniform3fv(info.location, info.size, glm::value_ptr(std::any_cast<glm::vec3>(uniform)));
                    break;
                case GL_FLOAT_VEC4:
                    glUniform4fv(info.location, info.size, glm::value_ptr(std::any_cast<glm::vec4>(uniform)));
                    break;
                case GL_DOUBLE:
                    glUniform1dv(info.location, info.size, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_VEC2:
                    glUniform2dv(info.location, info.size, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_VEC3:
                    glUniform3dv(info.location, info.size, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_VEC4:
                    glUniform4dv(info.location, info.size, std::any_cast<double*>(uniform));
                    break;
                case GL_INT:
                    glUniform1iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_INT_VEC2:
                    glUniform2iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_INT_VEC3:
                    glUniform3iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_INT_VEC4:
                    glUniform4iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_UNSIGNED_INT:
                    glUniform1uiv(info.location, info.size, std::any_cast<unsigned*>(uniform));
                    break;
                case GL_UNSIGNED_INT_VEC2:
                    glUniform2uiv(info.location, info.size, std::any_cast<unsigned*>(uniform));
                    break;
                case GL_UNSIGNED_INT_VEC3:
                    glUniform3uiv(info.location, info.size, std::any_cast<unsigned*>(uniform));
                    break;
                case GL_UNSIGNED_INT_VEC4:
                    glUniform4uiv(info.location, info.size, std::any_cast<unsigned*>(uniform));
                    break;
                case GL_BOOL:
                    glUniform1iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_BOOL_VEC2:
                    glUniform2iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_BOOL_VEC3:
                    glUniform3iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_BOOL_VEC4:
                    glUniform4iv(info.location, info.size, std::any_cast<int*>(uniform));
                    break;
                case GL_FLOAT_MAT2:
                    glUniformMatrix2fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_MAT3:
                    glUniformMatrix3fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_MAT4:
                    glUniformMatrix4fv(info.location, info.size, GL_FALSE, glm::value_ptr(std::any_cast<glm::mat4>(uniform)));
                    break;
                case GL_FLOAT_MAT2x3:
                    glUniformMatrix2x3fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_MAT2x4:
                    glUniformMatrix2x4fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_MAT3x2:
                    glUniformMatrix3x2fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_MAT3x4:
                    glUniformMatrix3x4fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_MAT4x2:
                    glUniformMatrix4x2fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_FLOAT_MAT4x3:
                    glUniformMatrix4x3fv(info.location, info.size, GL_FALSE, std::any_cast<float*>(uniform));
                    break;
                case GL_DOUBLE_MAT2:
                    glUniformMatrix2dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT3:
                    glUniformMatrix3dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT4:
                    glUniformMatrix4dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT2x3:
                    glUniformMatrix2x3dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT2x4:
                    glUniformMatrix2x4dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT3x2:
                    glUniformMatrix3x2dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT3x4:
                    glUniformMatrix3x4dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT4x2:
                    glUniformMatrix4x2dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_DOUBLE_MAT4x3:
                    glUniformMatrix4x3dv(info.location, info.size, GL_FALSE, std::any_cast<double*>(uniform));
                    break;
                case GL_SAMPLER_1D:
                case GL_SAMPLER_2D:
                case GL_SAMPLER_3D:
                case GL_SAMPLER_CUBE:
                case GL_SAMPLER_1D_SHADOW:
                case GL_SAMPLER_2D_SHADOW:
                case GL_SAMPLER_1D_ARRAY:
                case GL_SAMPLER_2D_ARRAY:
                case GL_SAMPLER_1D_ARRAY_SHADOW:
                case GL_SAMPLER_2D_ARRAY_SHADOW:
                case GL_SAMPLER_2D_MULTISAMPLE:
                case GL_SAMPLER_2D_MULTISAMPLE_ARRAY:
                case GL_SAMPLER_CUBE_SHADOW:
                case GL_SAMPLER_BUFFER:
                case GL_SAMPLER_2D_RECT:
                case GL_SAMPLER_2D_RECT_SHADOW:
                case GL_INT_SAMPLER_1D:
                case GL_INT_SAMPLER_2D:
                case GL_INT_SAMPLER_3D:
                case GL_INT_SAMPLER_CUBE:
                case GL_INT_SAMPLER_1D_ARRAY:
                case GL_INT_SAMPLER_2D_ARRAY:
                case GL_INT_SAMPLER_2D_MULTISAMPLE:
                case GL_INT_SAMPLER_2D_MULTISAMPLE_ARRAY:
                case GL_INT_SAMPLER_BUFFER:
                case GL_INT_SAMPLER_2D_RECT:
                    if(info.size != 1) {
                        spdlog::critical("fixme");
                        std::exit(1);
                    }
                    glUniform1i(info.location, std::any_cast<int>(uniform));
                    break;
                case GL_UNSIGNED_INT_SAMPLER_1D:
                case GL_UNSIGNED_INT_SAMPLER_2D:
                case GL_UNSIGNED_INT_SAMPLER_3D:
                case GL_UNSIGNED_INT_SAMPLER_CUBE:
                case GL_UNSIGNED_INT_SAMPLER_1D_ARRAY:
                case GL_UNSIGNED_INT_SAMPLER_2D_ARRAY:
                case GL_UNSIGNED_INT_SAMPLER_2D_MULTISAMPLE:
                case GL_UNSIGNED_INT_SAMPLER_2D_MULTISAMPLE_ARRAY:
                case GL_UNSIGNED_INT_SAMPLER_BUFFER:
                case GL_UNSIGNED_INT_SAMPLER_2D_RECT:
                    if(info.size != 1) {
                        spdlog::critical("fixme");
                        std::exit(1);
                    }
                    glUniform1ui(info.location, std::any_cast<unsigned>(uniform));
                    break;
                case GL_IMAGE_1D:
                case GL_IMAGE_2D:
                case GL_IMAGE_3D:
                case GL_IMAGE_2D_RECT:
                case GL_IMAGE_CUBE:
                case GL_IMAGE_BUFFER:
                case GL_IMAGE_1D_ARRAY:
                case GL_IMAGE_2D_ARRAY:
                case GL_IMAGE_2D_MULTISAMPLE:
                case GL_IMAGE_2D_MULTISAMPLE_ARRAY:
                case GL_INT_IMAGE_1D:
                case GL_INT_IMAGE_2D:
                case GL_INT_IMAGE_3D:
                case GL_INT_IMAGE_2D_RECT:
                case GL_INT_IMAGE_CUBE:
                case GL_INT_IMAGE_BUFFER:
                case GL_INT_IMAGE_1D_ARRAY:
                case GL_INT_IMAGE_2D_ARRAY:
                case GL_INT_IMAGE_2D_MULTISAMPLE:
                case GL_INT_IMAGE_2D_MULTISAMPLE_ARRAY:
                    if(info.size != 1) {
                        spdlog::critical("fixme");
                        std::exit(1);
                    }
                    glUniform1i(info.location, std::any_cast<int>(uniform));
                    break;
                case GL_UNSIGNED_INT_IMAGE_1D:
                case GL_UNSIGNED_INT_IMAGE_2D:
                case GL_UNSIGNED_INT_IMAGE_3D:
                case GL_UNSIGNED_INT_IMAGE_2D_RECT:
                case GL_UNSIGNED_INT_IMAGE_CUBE:
                case GL_UNSIGNED_INT_IMAGE_BUFFER:
                case GL_UNSIGNED_INT_IMAGE_1D_ARRAY:
                case GL_UNSIGNED_INT_IMAGE_2D_ARRAY:
                case GL_UNSIGNED_INT_IMAGE_2D_MULTISAMPLE:
                case GL_UNSIGNED_INT_IMAGE_2D_MULTISAMPLE_ARRAY:
                case GL_UNSIGNED_INT_ATOMIC_COUNTER:
                    if(info.size != 1) {
                        spdlog::critical("fixme");
                        std::exit(1);
                    }
                    glUniform1ui(info.location, std::any_cast<unsigned>(uniform));
                    break;
            }
        }

        struct gl_uniform_info 
        {
            std::string name;
            GLint location;
            GLint size;
            GLenum type;
        };

        unsigned m_program;
        std::map<std::string, gl_uniform_info> m_uniform_info;
    };


    gl_shader::gl_shader(std::string_view shader_name, const std::string& shader, unsigned type)
    {
        //spdlog::debug("Compiling shader \"{}\" with the following source: {}", shader_name, shader);

        index_ = glCreateShader(type);
        const char* shader_src = shader.c_str();
        glShaderSource(index_, 1, &shader_src, NULL);
        glCompileShader(index_);

        GLint success = 0;
        glGetShaderiv(index_, GL_COMPILE_STATUS, &success);
        if(!success) {
            GLint log_length;
            glGetShaderiv(index_, GL_INFO_LOG_LENGTH, &log_length);
            std::vector<char> log;
            log.resize(log_length);
            glGetShaderInfoLog(index_, log_length, NULL, log.data());
            spdlog::critical("Shader compilation of \"{}\"failed.\n{}", shader_name,  std::string{ log.begin(), log.end() });
            std::exit(1);
        }
    }

    gl_shader::gl_shader(std::string_view shader_name, const std::vector<uint8_t>& shader, unsigned type)
    {
        spdlog::debug("Compiling shader \"{}\" with the following source: {} bytes", shader_name, shader.size());

        index_ = glCreateShader(type);
        glShaderBinary(1, &index_, GL_SHADER_BINARY_FORMAT_SPIR_V_ARB, shader.data(), static_cast<GLsizei>(shader.size()));
        glSpecializeShaderARB(index_, entry_point_.c_str(), 0, nullptr, nullptr);
        
        GLint success = 0;
        glGetShaderiv(index_, GL_COMPILE_STATUS, &success);
        if(!success) {
            GLint log_length;
            glGetShaderiv(index_, GL_INFO_LOG_LENGTH, &log_length);
            std::vector<char> log;
            log.resize(log_length);
            glGetShaderInfoLog(index_, log_length, NULL, log.data());
            spdlog::critical("Shader compilation of \"{}\" failed.\n{}", shader_name, std::string{ log.begin(), log.end() });
            std::exit(1);
        }
    }

    shader_object::shader_object(std::shared_ptr<shader_object_impl> impl, color_target ct, std::string_view name, const nlohmann::json& cfg)
        : m_pimpl{ std::move(impl) }
        , m_name{ name }
        , m_color_target{ std::move(ct) }
    {
        auto shaders = m_pimpl->parse(m_name, cfg);
        m_pimpl->link(m_name, shaders);
    }

    void shader_object::apply() const
    {
        if(!m_pimpl) {
            spdlog::critical("shader_object::apply, implementation is null.");
            std::exit(1);
        }
        m_pimpl->apply();
        m_color_target.apply();
    }

    void shader_object::set_color_target(const color_target_description& desc)
    {
        m_color_target.update(desc);
    }

    shader_object::~shader_object()
    {
    }

    void shader_object::bind_texture(const std::vector<std::string>& bindname, const texture_object& texobj)
    {
        // appy shader, so we can get the uniform id from it.
        apply();
        if(!m_pimpl) {
            spdlog::critical("shader_object::apply, implementation is null.");
            std::exit(1);
        }
        m_pimpl->bind_texture(bindname, texobj);
    }

    std::any shader_object::get_uniform_id(std::string_view name)
    {
        return m_pimpl->get_uniform_id(name);
    }

    void shader_object::set_uniform(std::any id, const std::any& uniform, size_t length)
    {
        if(!uniform.has_value()) {
            spdlog::critical("uniforms must have values");
            std::exit(1);
        }

        m_pimpl->set_uniform(id, uniform, length);
    }

    // Expects objects, each object having a 'name' and 'shaders' attribute.
    // The name is the name of the shader program and the shaders is a list of objects
    // for the individual shaders.
    shader_map shader_object::create(const pipeline_factory& engine, const nlohmann::json& cfg)
    {
        if(engine.api_name() == "opengl") {
            shader_map programs;

            for(const auto& [program_name, program] : cfg.items()) {
                auto impl = std::shared_ptr<gl_shader_object_impl>(new gl_shader_object_impl);
                programs.emplace(std::make_pair(program_name, shader_object(std::move(impl), color_target::create(engine.api_name()), program_name, program)));
            }
            return programs;
        } else {
            spdlog::critical("unrecognised api specified '{}'", engine.api_name());
            std::exit(1);
        }
    }

}
