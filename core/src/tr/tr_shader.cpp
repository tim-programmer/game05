#include <ranges>

#include <spdlog/spdlog.h>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "core_util.h"

#include "tr_graphics_api.h"
#include "tr_shader.h"
#include "tr_uniform.h"
#include "resource.h"

namespace tr {

    using json = nlohmann::json;

    struct shader_object::shader_stage
    {
        shader_stage() = default;
        virtual ~shader_stage() = default;
    };
    
    namespace {
        void gl_clear_errors()
        {
            while(glGetError() != GL_NO_ERROR)
            {
                // do nothing
            }

        }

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
        //             log_throw("fixme");
        //     }
        //     return 0;
        // }

        struct gl_shader_stage final : public shader_object::shader_stage
        {
            gl_shader_stage() = delete;
            ~gl_shader_stage() { glDeleteShader(index_); }
            gl_shader_stage(std::string_view shader_name, const std::string& shader, unsigned type)
            {
                //spdlog::debug("Compiling shader \"{}\" with the following source: {}", shader_name, shader);

                index_ = glCreateShader(type);
                const char* shader_src = shader.c_str();
                glShaderSource(index_, 1, &shader_src, NULL);
                glCompileShader(index_);

                GLint success = 0;
                glGetShaderiv(index_, GL_COMPILE_STATUS, &success);
                if (!success) {
                    GLint log_length = 0;
                    glGetShaderiv(index_, GL_INFO_LOG_LENGTH, &log_length);
                    std::vector<char> log(static_cast<size_t>(std::max(log_length, 0)));
                    if (log_length > 0)
                        glGetShaderInfoLog(index_, log_length, NULL, log.data());
                    glDeleteShader(index_);
                    index_ = 0;
                    log_throw("Shader compilation of \"{}\" failed.\n{}", shader_name, std::string{ log.begin(), log.end() });
                }
            }

            /// @brief Construct a shader from a binary blob.
            gl_shader_stage(std::string_view shader_name, const std::vector<uint8_t>& shader, unsigned type)
            {
                spdlog::debug("Compiling shader \"{}\" with the following source: {} bytes", shader_name, shader.size());

                index_ = glCreateShader(type);
                glShaderBinary(1, &index_, GL_SHADER_BINARY_FORMAT_SPIR_V_ARB, shader.data(), static_cast<GLsizei>(shader.size()));
                glSpecializeShaderARB(index_, entry_point_.c_str(), 0, nullptr, nullptr);

                GLint success = 0;
                glGetShaderiv(index_, GL_COMPILE_STATUS, &success);
                if (!success) {
                    GLint log_length = 0;
                    glGetShaderiv(index_, GL_INFO_LOG_LENGTH, &log_length);
                    std::vector<char> log(static_cast<size_t>(std::max(log_length, 0)));
                    if (log_length > 0)
                        glGetShaderInfoLog(index_, log_length, NULL, log.data());
                    glDeleteShader(index_);
                    index_ = 0;
                    log_throw("Shader compilation of \"{}\" failed.\n{}", shader_name, std::string{ log.begin(), log.end() });
                }
            }
            unsigned index_ = 0;
            /// @brief Default entry point for shaders, can be overridden.
            std::string entry_point_ = "main";
        };

        shader_object::shader_stage_ptr gl_shader_factory(std::string_view shader_name, const std::string& content, std::string_view type)
        {
            if(content.empty() || content.size() == 0) {
                log_throw("No shader source found for \"{}\"", shader_name);
            }

            if(type == "vertex" || type == "vert" || type == "v") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_VERTEX_SHADER));
            } else if(type == "fragment" || type == "frag" || type == "f") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_FRAGMENT_SHADER));
            } else if(type == "geometry" || type == "geo" || type == "g") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_GEOMETRY_SHADER));
            } else if(type == "compute" || type == "comp" || type == "c") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_COMPUTE_SHADER));
            } else if(type == "tesselsation_evaluation" || type == "tess_eval" || type == "evaluation" || type == "eval") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_TESS_EVALUATION_SHADER));
            } else if(type == "tesselsation_control" || type == "tess_ctrl" || type == "control" || type == "ctrl") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_TESS_CONTROL_SHADER));
            }
            return nullptr;
        }

        shader_object::shader_stage_ptr gl_binary_shader_factory(std::string_view shader_name, const std::vector<uint8_t>& content, std::string_view type)
        {
            if(content.empty() || content.size() == 0) {
                log_throw("No shader binary data found for \"{}\"", shader_name);
            }

            if(type == "vertex" || type == "vert" || type == "v") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_VERTEX_SHADER));
            } else if(type == "fragment" || type == "frag" || type == "f") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_FRAGMENT_SHADER));
            } else if(type == "geometry" || type == "geo" || type == "g") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_GEOMETRY_SHADER));
            } else if(type == "compute" || type == "comp" || type == "c") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_COMPUTE_SHADER));
            } else if(type == "tesselsation_evaluation" || type == "tess_eval" || type == "evaluation" || type == "eval") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_TESS_EVALUATION_SHADER));
            } else if(type == "tesselsation_control" || type == "tess_ctrl" || type == "control" || type == "ctrl") {
                return shader_object::shader_stage_ptr(new gl_shader_stage(shader_name, content, GL_TESS_CONTROL_SHADER));
            }
            return nullptr;
        }

    }

    struct gl_shader_object_impl final : public shader_object::impl
    {
        gl_shader_object_impl() = default;
        virtual ~gl_shader_object_impl() 
        { 
            // spdlog::debug("Last use of shader program {}. Deleting shader.", m_program);
            glDeleteProgram(m_program); 
        }

        /// @brief Compile and link a series of shaders and store the program details internally.
        /// @param program_name Name of the program, used to generate a sstring purely for debugging/informational purposes.
        /// @param shader_list An array of maps, expected to be { "type":"vertex" }, { "shader":"shader source" } and have
        ///   type and shader fields at a minimum.
        void compileAndLink(const std::string& program_name, const std::vector<std::map<std::string, std::string>>& shader_list) override
        {
            std::vector<shader_object::shader_stage_ptr> interim;

            for(auto& stage : shader_list) {
                // expect 'type' and 'shader' fields.
                if(!stage.contains("type")) {
                    log_throw("Expected 'type' field in list of shader stages.");
                }
                if(!stage.contains("shader")) {
                    log_throw("Expected 'shader' field in list of shader stages.");
                }

                const std::string& shader_type{ stage.at("type") };
                const std::string& shader_name{ program_name  + ":" + shader_type };
                auto compiled_stage = gl_shader_factory(shader_name, stage.at("shader"), shader_type);

                interim.emplace_back(std::move(compiled_stage));
            }

            link(program_name, interim);
        }
        
        std::vector<shader_object::shader_stage_ptr> parse(std::string_view program_name, const nlohmann::json& cfg) override
        {
            std::vector<shader_object::shader_stage_ptr> shader_component_list;

            for(const auto& shader : cfg) {
                if(!shader.is_object()) {
                    log_throw("Expected shader to be an object, was {}.", shader.type_name());
                }

                const std::string shader_type{ shader["type"].get<std::string>() };
                const std::string shader_name = std::string(program_name)  + ":" + shader_type;

                shader_object::shader_stage_ptr stage{ nullptr };

                if(shader.contains("file")) {
                    const std::string filename{ shader["file"].get<std::string>() };

                    const bool is_binary_shader = filename.contains(".spv") ? true : false;

                    if(is_binary_shader) {
                        stage = gl_binary_shader_factory(shader_name, resource::load_binary(filename), shader_type);
                    } else {
                        stage = gl_shader_factory(shader_name, resource::load(filename), shader_type);
                    }

                } else if(shader.contains("shader")) {
                    stage = gl_shader_factory(shader_name, shader["shader"].get<std::string>(), shader_type);
                } else {
                    log_throw("Expected shader to specify \"file\" and \"type\" fields.");
                }

                if(!stage) {
                    log_throw("Unable to convert shader type ({}) to a shader.", shader_type);
                }

                if(shader.contains("entry_point")) {
                    auto gl_stage_ptr = static_cast<gl_shader_stage*>(stage.get());
                    if(gl_stage_ptr == nullptr) {
                        log_throw("Unable to up-cast pointer to derived type.");
                    }
                    gl_stage_ptr->entry_point_ = shader["entry_point"].get<std::string>();
                    spdlog::debug("Setting entry point for shader \"{}\" to \"{}\"", shader_name, gl_stage_ptr->entry_point_);
                }

                shader_component_list.emplace_back(std::move(stage));
            }
            return shader_component_list;
        }

        void link(std::string_view name, const std::vector<shader_object::shader_stage_ptr>& shader_list) override
        {
            m_program = glCreateProgram();
            for(auto& stage : shader_list) {
                auto gl_stage_ptr = static_cast<gl_shader_stage*>(stage.get());
                if(gl_stage_ptr == nullptr) {
                    log_throw("Unable to up-cast pointer to derived type.");
                }
                glAttachShader(m_program, gl_stage_ptr->index_);
            }

            glLinkProgram(m_program);
            GLint success = 0;
            glGetProgramiv(m_program, GL_LINK_STATUS, &success);
            if (!success) {
                GLint log_length = 0;
                glGetProgramiv(m_program, GL_INFO_LOG_LENGTH, &log_length);
                std::string log_str;
                if (log_length > 0) {
                    std::vector<char> log(static_cast<size_t>(log_length));
                    glGetProgramInfoLog(m_program, log_length, nullptr, log.data());
                    log_str.assign(log.data());
                }
                log_throw("Shader program linking of \"{}\" failed.\n{}", name, log_str);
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
                gl_clear_errors();
                glGetActiveUniform(m_program, (GLuint) n, max_length, &length, &size, &type, buffer.data());
                GLenum err = GL_NO_ERROR;
                if(length <= 0 || (err = glGetError()) != GL_NO_ERROR) {
                    log_throw("Error getting uniform information. shader({}); GLerror:0x{:04x}; length: {}", name, static_cast<int>(err), length);
                }
                const std::string uniform_name(buffer.data(), length);
                GLint location = glGetUniformLocation(m_program, uniform_name.c_str());
                m_uniform_info[uniform_name] = gl_uniform_info(uniform_name, location, size, type);
                spdlog::debug("Uniform({}): {} {} {} {}", name, uniform_name, static_cast<unsigned>(location), static_cast<unsigned>(size), static_cast<unsigned>(type));
            }

            // Always detach shaders after a successful link.
            for(auto& stage : shader_list) {
                auto gl_stage_ptr = static_cast<gl_shader_stage*>(stage.get());
                if(gl_stage_ptr == nullptr) {
                        log_throw("Unable to up-cast pointer to derived type.");
                }
                glDetachShader(m_program, gl_stage_ptr->index_);
            }
        }

        void apply() const override
        {
            glUseProgram(m_program);
        }

        void ensureActive(const char* action) const
        {
            GLint activeProgram = 0;
            glGetIntegerv(GL_CURRENT_PROGRAM, &activeProgram);
            if (static_cast<unsigned>(activeProgram) != m_program)
                log_throw("Attempt to {} on inactive shader. active: {}, expected: {}", action, activeProgram, m_program);
        }

        void bindTexture(const std::vector<std::string>& bindnames, texture_object_ptr texobj) const override
        {
            ensureActive("bind texture");

            auto any_bp = texobj->bindpoint();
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
                log_throw("texture object id list was non-existant.");
            }
        }

        std::any getUniformId(std::string_view name) const override
        {
            auto it = m_uniform_info.find(std::string(name));
            if(it == m_uniform_info.end()) {
                log_throw("uniform name {} not found in shader.", name);
            }
            return it->second;
        }

        void setUniform(std::any id, const texture_object_ptr& tex) const override 
        {
            ensureActive("set uniform");

            gl_uniform_info info;
            if(id.type() == typeid(std::string) || id.type() == typeid(const char*)) {
                std::string name;
                if(id.type() == typeid(std::string)) {
                    name = std::any_cast<std::string>(id);
                } else if(id.type() == typeid(const char*)) {
                    name = std::any_cast<const char*>(id);
                }
                auto it = m_uniform_info.find(name);
                if(it == m_uniform_info.end()) {
                    log_throw("uniform name {} not found in shader.", name);
                }
                info = std::any_cast<gl_uniform_info>(it->second);
            } else {
                info = std::any_cast<gl_uniform_info>(id);
            }

            auto any_bp = tex->bindpoint();
            if(any_bp.has_value()) {
                auto bp_list = std::any_cast<std::vector<unsigned>>(any_bp);
                if(bp_list.size() != 1) {
                    log_throw("Expected exactly one bind point for texture when setting single texture uniform.");
                }
                
                glUniform1i(info.location, bp_list[0]);
            } else {
                log_throw("texture object id list was non-existant.");
            }
        }

        void setUniform(std::any id, const std::any& uniform, size_t length) const override
        {
            ensureActive("set uniform");

            gl_uniform_info info;
            if(id.type() == typeid(std::string) || id.type() == typeid(const char*)) {
                std::string name;
                if(id.type() == typeid(std::string)) {
                    name = std::any_cast<std::string>(id);
                } else if(id.type() == typeid(const char*)) {
                    name = std::any_cast<const char*>(id);
                }
                auto it = m_uniform_info.find(name);
                if(it == m_uniform_info.end()) {
                    log_throw("uniform name {} not found in shader.", name);
                }
                info = std::any_cast<gl_uniform_info>(it->second);
            } else {
                info = std::any_cast<gl_uniform_info>(id);
            }

            (void) length;
            //const size_t c4omputed_size = gl_uniform_size(info.type) * info.size;
            //spdlog::info("Uniform({}) computed_size = {}, passed in size = {}", info.name, computed_size, length);

            switch(info.type) {
                case GL_FLOAT:
                    glUniform1f(info.location, std::any_cast<float>(uniform));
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
                        log_throw("fixme");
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
                        log_throw("fixme");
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
                        log_throw("fixme");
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
                        log_throw("fixme");
                    }
                    glUniform1ui(info.location, std::any_cast<unsigned>(uniform));
                    break;
            }
        }

        int getAttributeLocation(std::string_view name) const override
        {
            const std::string key(name);
            return glGetAttribLocation(m_program, key.c_str());
        }

        struct gl_uniform_info 
        {
            std::string name;
            GLint location;
            GLint size;
            GLenum type;
        };

        unsigned m_program{ 0 };
        std::map<std::string, gl_uniform_info> m_uniform_info;
    };

    shader_object::shader_object(impl_ptr impl, const std::string& name, const nlohmann::json& cfg)
        : m_pimpl{ std::move(impl) }
        , m_name{ name }
    {
        auto shaders = m_pimpl->parse(m_name, cfg);
        m_pimpl->link(m_name, shaders);

        if(cfg.contains("texture_uniform")) {
            setTextureUniformName(cfg["texture_uniform"].get<std::string>());
        }
    }

    shader_object::shader_object(impl_ptr impl, const std::string& name, const std::vector<std::map<std::string, std::string>>& shader_list)
        : m_pimpl{ std::move(impl) }
        , m_name{ name }
    {
        m_pimpl->compileAndLink(name, shader_list);
    }

    void shader_object::apply() const
    {
        m_pimpl->apply();
        if(m_color_target) {
            m_color_target->apply();
        }
    }

    void shader_object::setColorTarget(const color_target_ptr& ct)
    {
        m_color_target = ct;
    }

    shader_object::~shader_object()
    {
    }

    void shader_object::bindTexture(const std::vector<std::string>& bindnames, texture_object_ptr texobj)
    {
        // appy shader, so we can get the uniform id from it.
        apply();
        m_pimpl->bindTexture(bindnames, texobj);
    }

    std::any shader_object::getUniformId(std::string_view name)
    {
        return m_pimpl->getUniformId(name);
    }

    void shader_object::setTextureUniformName(std::string_view name)
    {
        m_texture_uniform_id = m_pimpl->getUniformId(name);
    }

    std::any shader_object::getTextureUniform()
    {
        // Cache the texture uniform ID on first call
        if(!m_texture_uniform_id.has_value()) {
            m_texture_uniform_id = m_pimpl->getUniformId("uTexture");
        }
        return m_texture_uniform_id;
    }

    void shader_object::setUniform(std::any id, const texture_object_ptr& tex)
    {
        if(!id.has_value()) {
            log_throw("uniform id must have a value");
        }
        if(!tex) {
            log_throw("Texture object must be valid.");
        }

        m_pimpl->setUniform(id, tex);
    }

    void shader_object::setUniform(std::any id, const std::any& uniform, size_t length)
    {
        if(!uniform.has_value()) {
            log_throw("uniforms must have values");
        }

        m_pimpl->setUniform(id, uniform, length);
    }

    // Expects objects, each object having a 'name' and 'shaders' attribute.
    // The name is the name of the shader program and the shaders is a list of objects
    // for the individual shaders.
    shader_map shader_object::create(const graphics_api& engine, const nlohmann::json& cfg)
    {
        if(engine.api_name() == "opengl") {
            shader_map programs;

            for(const auto& [program_name, program] : cfg.items()) {
                programs.emplace(std::make_pair(program_name, new shader_object(impl_ptr(new gl_shader_object_impl), program_name, program)));
            }
            return programs;
        } else {
            log_throw("unrecognised api specified '{}'", engine.api_name());
        }
    }

    shader_ptr shader_object::create(const graphics_api& engine, const std::string& program_name, const std::vector<std::map<std::string, std::string>>& shader_list)
    {
        if(engine.api_name() == "opengl") {
            return shader_ptr{ new shader_object(impl_ptr(new gl_shader_object_impl), program_name, shader_list) };
        } else {
            log_throw("unrecognised api specified '{}'", engine.api_name());
        }
    }
}
