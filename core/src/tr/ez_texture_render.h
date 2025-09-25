#pragma once

#include "tr_pipeline_factory.h"

namespace tr {

    /**
     * @brief A simple/easy to use texture renderer. Renders the texture as a full-screen quad. 
     *   Of course if you are rendering into a framebuffer ymmv.
     *   No expense spared, no money down. It comes with it's own built in shader program for
     *   rendering.
     */
    class ez_texture_renderer
    {
    public:
        struct ez_verticies {
            glm::vec2 pos;
            glm::vec2 tex;
        };

        explicit ez_texture_renderer(tr::pipeline_factory& graphics_engine, bool texture_invert = false)
            : m_vto(graphics_engine.create_vertex_object())
        {
            tr::vertex_format_list_t vertex_fmt{
                // attribute 0 is the position
                tr::vertex_format{ "sb:ez_verticies:pos", 0, 2, tr::data_format::FLOAT32, offsetof(ez_verticies, pos) },
                // attribute 1 is the texture co-ordinates.
                tr::vertex_format{ "sb:ez_verticies:tex", 1, 2, tr::data_format::FLOAT32, offsetof(ez_verticies, tex) },
            };
            m_vto.add<ez_verticies>(vertex_fmt);
            // not indexed.
            m_vto.build(false);

            const float verticies[] = {
                -1.0f,  1.0f, 0.0f, texture_invert ? 0.f : 1.0f,
                -1.0f, -1.0f, 0.0f, texture_invert ? 1.f : 0.0f,
                1.0f,  1.0f, 1.0f, texture_invert ? 0.f : 1.0f,
                1.0f, -1.0f, 1.0f, texture_invert ? 1.f : 0.0f,
            };

            m_vto.update(tr::vertex_object::update_type::vertex, 0, verticies, 4, sizeof(ez_verticies));
            m_vto.set_primitive(tr::primitive::triangle_strips);

            if(!m_shader) {
                std::vector<std::map<std::string, std::string>> shader_list;
                std::map<std::string, std::string> vs;
                vs["type"] = "vertex";
                vs["shader"] = vert_shader;
                std::map<std::string, std::string> fs;
                fs["type"] = "fragment";
                fs["shader"] = frag_shader;
                shader_list.emplace_back(vs);
                shader_list.emplace_back(fs);
                m_shader = graphics_engine.create_shader("ez_texture_shader", shader_list);
            } 
            m_tex_uniform_id = m_shader->get_uniform_id("texture1");
        }

        ~ez_texture_renderer() = default;

        void render(tr::texture_object_ptr tex)
        {
            m_shader->apply();
            m_shader->set_uniform(m_tex_uniform_id, 0, sizeof(int));
            m_vto.bind();
            tex->bind();
            m_vto.draw();
        }

        void destroy()
        {
            m_shader.reset();
        }
    private:
        tr::vertex_object m_vto;
        static inline tr::shader_ptr m_shader;
        std::any m_tex_uniform_id;
        inline static const std::string vert_shader{ "#version 330 core\nlayout (location = 0) in vec3 a_pos;\nlayout (location = 1) in vec2 a_tex_coord;\nout vec2 TexCoord;\nvoid main(){gl_Position = vec4(a_pos, 1.0);\nTexCoord = a_tex_coord;}" };
        inline static const std::string frag_shader{ "#version 330 core\nin vec2 TexCoord;\nout vec4 FragColor;\nuniform sampler2D texture1;\nvoid main(){FragColor = texture(texture1, TexCoord);}" };

        ez_texture_renderer() = delete;
    };

}
