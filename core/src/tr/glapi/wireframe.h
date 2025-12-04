#pragma once

#include <cmath>
#include <glm/gtc/type_ptr.hpp>
#include <glad/gl.h>

#include "application.h"
#include "tr_vertex.h"
#include "tr_debug.h"
#include "tr_shader.h"
#include "core_util.h"

namespace tr {
    struct vertex {
        glm::vec3 position;
        glm::vec3 color;
    };
}

namespace {  
    const char* vertShaderSrc = R"(
        #version 330 core
        layout(location = 0) in vec3 aPos;
        layout(location = 1) in vec3 aColor;
        uniform mat4 uProjectionMatrix;
        uniform mat4 uViewMatrix;
        out vec4 vColor;
        void main() {
            gl_Position = uProjectionMatrix * uViewMatrix * vec4(aPos, 1.0);
            vColor = vec4(aColor, 1.0);
        }
        )";

    const char* fragShaderSrc = R"(
        #version 330 core
        uniform vec4 uColor;
        in vec4 vColor;
        out vec4 FragColor;
        void main() { FragColor = vColor * uColor; }
        )";

    // // Returns all points for wireframe sphere model (latitude and longitude circles)
    // std::vector<glm::vec3> WireframeSpherePoints(const glm::vec3& origin, float radius, int numLat, int numLon)
    // {
    //     std::vector<glm::vec3> points;

    //     // Latitude rings (excluding poles)
    //     for (int i = 1; i < numLat; ++i) {
    //         float theta = glm::pi<float>() * i / numLat; // polar angle
    //         float z = radius * cos(theta);
    //         float ringRadius = radius * sin(theta);

    //         for (int j = 0; j <= numLon; ++j) { // closed ring
    //             float phi = glm::two_pi<float>() * j / numLon;
    //             float x = ringRadius * cos(phi);
    //             float y = ringRadius * sin(phi);
    //             points.push_back(origin + glm::vec3(x, y, z));
    //         }
    //     }

    //     // Longitude rings
    //     for (int j = 0; j < numLon; ++j) {
    //         float phi = glm::two_pi<float>() * j / numLon;
    //         float cosPhi = cos(phi);
    //         float sinPhi = sin(phi);
    //         for (int i = 0; i <= numLat; ++i) {
    //             float theta = glm::pi<float>() * i / numLat;
    //             float x = radius * sin(theta) * cosPhi;
    //             float y = radius * sin(theta) * sinPhi;
    //             float z = radius * cos(theta);
    //             points.emplace_back(origin + glm::vec3(x, y, z));
    //         }
    //     }

    //     return points;
    // }

    // Generates points and index pairs for GL_LINES wireframe sphere
    void WireframeSphere(
        const glm::vec3& origin,
        float radius,
        int numLat,      // Number of latitude rings (excluding poles)
        int numLon,      // Number of longitude slices
        std::vector<tr::vertex>& outPoints,
        std::vector<unsigned int>& outIndices
    ) {
        // 1. Generate points
        outPoints.clear();
        outIndices.clear();

        // Poles
        outPoints.push_back(tr::vertex{ origin + glm::vec3(0, 0, +radius), glm::vec3(1, 1, 1) }); // north pole
        outPoints.push_back(tr::vertex{ origin + glm::vec3(0, 0, -radius), glm::vec3(1, 1, 1) }); // south pole

        // Latitude rings (excluding poles)
        for (int i = 1; i < numLat; ++i) {
            float theta = glm::pi<float>() * i / numLat; // polar angle
            float z = radius * cos(theta);
            float ringRadius = radius * sin(theta);
            for (int j = 0; j < numLon; ++j) {
                float phi = glm::two_pi<float>() * j / numLon;
                float x = ringRadius * cos(phi);
                float y = ringRadius * sin(phi);
                outPoints.push_back(tr::vertex{ origin + glm::vec3(x, y, z), glm::vec3(1, 1, 1) });
            }
        }

        // 2. Generate GL_LINES indices
        int northPoleIdx = 0;
        int southPoleIdx = 1;
        int firstRingIdx = 2;

        // Longitude lines (pole to pole)
        for (int j = 0; j < numLon; ++j) {
            // North pole to first latitude ring
            outIndices.push_back(northPoleIdx);
            outIndices.push_back(firstRingIdx + j);

            // South pole to last latitude ring
            int lastRingIdx = firstRingIdx + (numLat - 2) * numLon;
            outIndices.push_back(southPoleIdx);
            outIndices.push_back(lastRingIdx + j);
        }

        // Latitude rings
        for (int i = 0; i < numLat - 1; ++i) {
            int ringStart = firstRingIdx + i * numLon;
            for (int j = 0; j < numLon; ++j) {
                int nextJ = (j + 1) % numLon;
                // Connect points in the ring
                outIndices.push_back(ringStart + j);
                outIndices.push_back(ringStart + nextJ);
            }
        }

        // Vertical lines between latitude rings
        for (int i = 0; i < numLat - 2; ++i) {
            int ringA = firstRingIdx + i * numLon;
            int ringB = ringA + numLon;
            for (int j = 0; j < numLon; ++j) {
                outIndices.push_back(ringA + j);
                outIndices.push_back(ringB + j);
            }
        }
    }
}

namespace tr::debug::gl {
    class wireframe_impl : public wireframe::impl {
    public:
        wireframe_impl(wireframe::shape s, const glm::vec3& origin, const glm::vec3& end, const glm::vec4& color)
            : impl(s, origin, end, color)
            , m_vto(core::application::get().getGraphics().createVertexObject())
        {
            init();
        }

        wireframe_impl()
            : impl()
            , m_vto(core::application::get().getGraphics().createVertexObject())
        {
            init();
        }

        void init()
        {
            tr::vertex_format_list_t vertex_fmt{
                // attribute 0 is the position
                tr::vertex_format{ "position", 0, 3, tr::data_format::FLOAT32, offsetof(vertex, position) },
                tr::vertex_format{ "color",    1, 3, tr::data_format::FLOAT32, offsetof(vertex, color) },
            };
            m_vto.setPrimitive(tr::primitive::lines);
            m_vto.add<vertex>(vertex_fmt);
            m_vto.build(true, tr::data_format::UINT32);

            update();

            // Compile shaders
            if(!m_shader) {
                std::vector<std::map<std::string, std::string>> shader_list;
                std::map<std::string, std::string> vs;
                vs["type"] = "vertex";
                vs["shader"] = vertShaderSrc;
                std::map<std::string, std::string> fs;
                fs["type"] = "fragment";
                fs["shader"] = fragShaderSrc;
                shader_list.emplace_back(vs);
                shader_list.emplace_back(fs);
                auto& gfx = core::application::get().getGraphics();
                m_shader = gfx.createShader("wireframe_shader", shader_list);
            } 
            m_proj_loc = m_shader->getUniformId("uProjectionMatrix");
            m_view_loc = m_shader->getUniformId("uViewMatrix");
            m_color_loc = m_shader->getUniformId("uColor");
        }

        ~wireframe_impl() override
        {
            // glDeleteBuffers(1, &m_ibo);
            // glDeleteBuffers(1, &m_vbo);
            // glDeleteVertexArrays(1, &m_vao);
        }

        void update()
        {
            m_update = false;

            // Update vertex and index buffers based on shape, origin, end, color, etc.
            // This is a placeholder implementation.
            m_vertices.clear();
            m_indices.clear();

            switch(m_shape) {
                case wireframe::shape::line:
                    m_vertices.push_back(vertex{ m_origin, glm::vec3(1,1,1) });
                    m_vertices.push_back(vertex{ m_end,    glm::vec3(1,1,1) });
                    m_indices.push_back(0);
                    m_indices.push_back(1);
                    break;
                case wireframe::shape::box:
                    // Compute box vertices and indices
                    computeBox();
                    break;
                case wireframe::shape::sphere:
                    // Compute sphere vertices and indices
                    computeSphere();
                    break;
                case wireframe::shape::circle:
                    // Compute circle vertices and indices
                    computeCircle();
                    break;
                case wireframe::shape::cone:
                    // Compute cone vertices and indices
                    computeCone();
                    break;
                case wireframe::shape::axis:
                    // Compute axis vertices and indices
                    computeAxis();
                    break;
            }

            // Upload to GPU buffers (VBO, IBO)
            // glBindVertexArray(m_vao);
            // glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            // glBufferData(GL_ARRAY_BUFFER, m_vertices.size() * sizeof(glm::vec3), m_vertices.data(), GL_STATIC_DRAW);

            // glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
            // glBufferData(GL_ELEMENT_ARRAY_BUFFER, m_indices.size() * sizeof(uint32_t), m_indices.data(), GL_STATIC_DRAW);
            m_vto.update(0, m_vertices);
            m_vto.update(m_indices);
        }

        void computeBox()
        {
            // Placeholder for box computation
            const glm::vec3& min = m_origin;
            const glm::vec3& max = m_end;
            m_vertices.emplace_back(vertex{ glm::vec3{min.x, min.y, min.z}, glm::vec3(1,1,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{max.x, min.y, min.z}, glm::vec3(1,1,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{max.x, max.y, min.z}, glm::vec3(1,1,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{min.x, max.y, min.z}, glm::vec3(1,1,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{min.x, min.y, max.z}, glm::vec3(1,1,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{max.x, min.y, max.z}, glm::vec3(1,1,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{max.x, max.y, max.z}, glm::vec3(1,1,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{min.x, max.y, max.z}, glm::vec3(1,1,1) });

            m_indices.emplace_back(0); m_indices.emplace_back(1); 
            m_indices.emplace_back(1); m_indices.emplace_back(2); 
            m_indices.emplace_back(2); m_indices.emplace_back(3);
            m_indices.emplace_back(3); m_indices.emplace_back(0);
            m_indices.emplace_back(4); m_indices.emplace_back(5); 
            m_indices.emplace_back(5); m_indices.emplace_back(6); 
            m_indices.emplace_back(6); m_indices.emplace_back(7);
            m_indices.emplace_back(7); m_indices.emplace_back(4);
            m_indices.emplace_back(0); m_indices.emplace_back(4);
            m_indices.emplace_back(1); m_indices.emplace_back(5);
            m_indices.emplace_back(2); m_indices.emplace_back(6);
            m_indices.emplace_back(3); m_indices.emplace_back(7);
        }

        void computeAxis()
        {
            m_vertices.emplace_back(vertex{ glm::vec3{ 0.0f, 0.0f, 0.0f }, glm::vec3(1,0,0) });
            m_vertices.emplace_back(vertex{ glm::vec3{ 1.0f, 0.0f, 0.0f }, glm::vec3(1,0,0) });
            
            m_vertices.emplace_back(vertex{ glm::vec3{ 0.0f, 0.0f, 0.0f }, glm::vec3(0,1,0) });
            m_vertices.emplace_back(vertex{ glm::vec3{ 0.0f, 1.0f, 0.0f }, glm::vec3(0,1,0) });

            m_vertices.emplace_back(vertex{ glm::vec3{ 0.0f, 0.0f, 0.0f }, glm::vec3(0,0,1) });
            m_vertices.emplace_back(vertex{ glm::vec3{ 0.0f, 0.0f, 1.0f }, glm::vec3(0,0,1) });

            m_indices.emplace_back(0); m_indices.emplace_back(1); 
            m_indices.emplace_back(2); m_indices.emplace_back(3); 
            m_indices.emplace_back(4); m_indices.emplace_back(5);
        }

        void computeSphere()
        {
            const float radius = glm::length(m_end - m_origin);
            WireframeSphere(m_origin, radius, 10, 10, m_vertices, m_indices);
        }

        void computeCircle()
        {
            // Placeholder for circle computation
        }

        void computeCone()
        {
            // Placeholder for cone computation
        }

        void draw(const glm::mat4& projection, const glm::mat4& view) const noexcept override
        {
            glEnable(GL_LINE_SMOOTH);
            glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

            // Implement wireframe drawing logic here
            m_shader->apply();
            //glEnable(GL_DEPTH_TEST);
            m_shader->setUniform(m_proj_loc, projection, sizeof(projection));
            m_shader->setUniform(m_view_loc, view, sizeof(view));
            m_shader->setUniform(m_color_loc, m_color, sizeof(m_color));

            m_vto.bind();
            m_vto.draw();
            //glDrawElements(GL_LINES, m_indices.size(), GL_UNSIGNED_INT, 0); 
        }

    private:
        // Internal resources for rendering wireframes (shaders, buffers, etc)
        shader_ptr m_shader;
        vertex_object m_vto;
        // unsigned m_vao{ 0 };
        // unsigned m_vbo{ 0 };
        // unsigned m_ibo{ 0 };
        std::any m_proj_loc{ 0 };
        std::any m_view_loc{ 0 };
        std::any m_color_loc{ 0 };
        mutable std::vector<vertex> m_vertices;
        mutable std::vector<uint32_t> m_indices;
    };
}