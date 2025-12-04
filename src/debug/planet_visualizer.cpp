#include "planet_visualizer.h"

#include <imgui.h>
#include <FastNoiseLite.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <cmath>

#include "tr/tr_texture.h"

namespace debug {

    void planet_visualizer::init()
    {
        generateIcosahedron();
    }

    void planet_visualizer::generateIcosahedron()
    {
        m_vertices.clear();
        m_indices.clear();
        
        // Golden ratio for icosahedron construction
        const float phi = (1.0f + std::sqrt(5.0f)) / 2.0f;
        const float a = 1.0f;
        const float b = 1.0f / phi;
        
        // 12 vertices of icosahedron (normalized to unit sphere)
        std::vector<glm::vec3> positions = {
            {-b,  a,  0}, { b,  a,  0}, {-b, -a,  0}, { b, -a,  0},
            { 0, -b,  a}, { 0,  b,  a}, { 0, -b, -a}, { 0,  b, -a},
            { a,  0, -b}, { a,  0,  b}, {-a,  0, -b}, {-a,  0,  b}
        };
        
        // Normalize to unit sphere
        for(auto& pos : positions) {
            pos = glm::normalize(pos);
        }
        
        // Convert to vertices with normals (for sphere, normal = position)
        for(const auto& pos : positions) {
            m_vertices.push_back({pos, pos});
        }
        
        // 20 triangular faces of icosahedron
        std::vector<std::array<unsigned int, 3>> faces = {
            {0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11},
            {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
            {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9},
            {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}
        };
        
        // Flatten faces into index buffer
        for(const auto& face : faces) {
            m_indices.push_back(face[0]);
            m_indices.push_back(face[1]);
            m_indices.push_back(face[2]);
        }

        // Optional initial subdivision
        if(m_subdivisions > 0) {
            subdivideMesh(m_subdivisions);
        }
        // Apply initial terrain
        applyNoiseTerrain(m_noise_amplitude, m_noise_frequency, m_noise_octaves, m_noise_lacunarity, m_noise_gain);
    }

    // Helper to get/create midpoint vertex between two indices, caching to avoid duplicates
    static unsigned int midpointIndex(
        unsigned int i0, unsigned int i1,
        std::vector<debug::Vertex>& vertices,
        std::map<std::pair<unsigned int, unsigned int>, unsigned int>& cache)
    {
        auto key = (i0 < i1) ? std::make_pair(i0, i1) : std::make_pair(i1, i0);
        auto it = cache.find(key);
        if(it != cache.end()) return it->second;
        glm::vec3 pos = glm::normalize((vertices[i0].position + vertices[i1].position) * 0.5f);
        unsigned int newIdx = static_cast<unsigned int>(vertices.size());
        vertices.push_back({pos, pos});
        cache[key] = newIdx;
        return newIdx;
    }

    void planet_visualizer::subdivideMesh(int levels)
    {
        for(int level = 0; level < levels; ++level) {
            std::vector<unsigned int> new_indices;
            new_indices.reserve(m_indices.size() * 4);
            std::map<std::pair<unsigned int, unsigned int>, unsigned int> cache;
            for(size_t i = 0; i < m_indices.size(); i += 3) {
                unsigned int i0 = m_indices[i];
                unsigned int i1 = m_indices[i + 1];
                unsigned int i2 = m_indices[i + 2];
                unsigned int a = midpointIndex(i0, i1, m_vertices, cache);
                unsigned int b = midpointIndex(i1, i2, m_vertices, cache);
                unsigned int c = midpointIndex(i2, i0, m_vertices, cache);
                // Create 4 new triangles
                new_indices.insert(new_indices.end(), { i0, a, c });
                new_indices.insert(new_indices.end(), { i1, b, a });
                new_indices.insert(new_indices.end(), { i2, c, b });
                new_indices.insert(new_indices.end(), { a, b, c });
            }
            m_indices.swap(new_indices);
        }
    }

    void planet_visualizer::applyNoiseTerrain(float amplitude, float frequency, int octaves, float lacunarity, float gain)
    {
        FastNoiseLite noise;
        noise.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
        noise.SetFrequency(frequency);
        // Apply fractal settings via manual accumulation (FastNoiseLite supports fractal, but manual keeps explicit control)
        for(auto& v : m_vertices) {
            glm::vec3 p = v.position;
            float amp = amplitude;
            float freq = frequency;
            float value = 0.0f;
            for(int o = 0; o < octaves; ++o) {
                value += amp * noise.GetNoise(p.x * freq, p.y * freq, p.z * freq);
                freq *= lacunarity;
                amp *= gain;
            }
            // Displace along normal (which is unit length)
            float radius = 1.0f + value;
            v.position = glm::normalize(p) * radius;
            v.normal = glm::normalize(v.position);
        }
    }

    void planet_visualizer::onUpdate(float delta)
    {
        (void) delta;
    }

    void planet_visualizer::onRender()
    {
        if(ImGui::Begin("Planet Visualizer", &m_shown)) {
            
            ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
            ImVec2 canvas_size = ImGui::GetContentRegionAvail();
            ImVec2 canvas_center = ImVec2(canvas_pos.x + canvas_size.x * 0.5f, canvas_pos.y + canvas_size.y * 0.5f);
            
            // Create invisible button for interaction
            ImGui::InvisibleButton("canvas", canvas_size, ImGuiButtonFlags_MouseButtonLeft);
            const bool is_hovered = ImGui::IsItemHovered();
            const bool is_active = ImGui::IsItemActive();
            
            // Handle mouse rotation
            ImGuiIO& io = ImGui::GetIO();
            if(is_active && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                if(!m_is_rotating) {
                    m_is_rotating = true;
                    m_last_mouse_pos = ImGui::GetMousePos();
                }
                ImVec2 mouse_pos = ImGui::GetMousePos();
                ImVec2 delta = ImVec2(mouse_pos.x - m_last_mouse_pos.x, mouse_pos.y - m_last_mouse_pos.y);
                m_rotation.x += delta.x * 0.01f; // yaw
                m_rotation.y += delta.y * 0.01f; // pitch
                m_rotation.y = glm::clamp(m_rotation.y, -glm::half_pi<float>(), glm::half_pi<float>());
                m_last_mouse_pos = mouse_pos;
            } else {
                m_is_rotating = false;
            }
            
            // Handle zoom with mouse wheel
            if(is_hovered && io.MouseWheel != 0.0f) {
                m_zoom += io.MouseWheel * 20.0f;
                m_zoom = glm::clamp(m_zoom, 50.0f, 500.0f);
            }
            
            // Build rotation matrix
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::rotate(model, m_rotation.x, glm::vec3(0, 1, 0)); // yaw around Y
            model = glm::rotate(model, m_rotation.y, glm::vec3(1, 0, 0)); // pitch around X
            
            // Render mesh
            ImDrawList* draw_list = ImGui::GetWindowDrawList();
            
            // Draw wireframe edges
            for(size_t i = 0; i < m_indices.size(); i += 3) {
                unsigned int i0 = m_indices[i];
                unsigned int i1 = m_indices[i + 1];
                unsigned int i2 = m_indices[i + 2];
                
                glm::vec3 v0 = glm::vec3(model * glm::vec4(m_vertices[i0].position, 1.0f));
                glm::vec3 v1 = glm::vec3(model * glm::vec4(m_vertices[i1].position, 1.0f));
                glm::vec3 v2 = glm::vec3(model * glm::vec4(m_vertices[i2].position, 1.0f));
                
                ImVec2 p0, p1, p2;
                projectToScreen(v0, p0, canvas_center, m_zoom);
                projectToScreen(v1, p1, canvas_center, m_zoom);
                projectToScreen(v2, p2, canvas_center, m_zoom);
                
                // Draw triangle edges
                draw_list->AddLine(p0, p1, IM_COL32(100, 200, 255, 255), 1.5f);
                draw_list->AddLine(p1, p2, IM_COL32(100, 200, 255, 255), 1.5f);
                draw_list->AddLine(p2, p0, IM_COL32(100, 200, 255, 255), 1.5f);
            }
            
            // Draw vertices as points
            for(const auto& vertex : m_vertices) {
                glm::vec3 v = glm::vec3(model * glm::vec4(vertex.position, 1.0f));
                ImVec2 p;
                projectToScreen(v, p, canvas_center, m_zoom);
                draw_list->AddCircleFilled(p, 3.0f, IM_COL32(255, 255, 255, 255));
            }
            
            ImGui::End();

            ImGui::Begin("Planet Settings");
            
            ImGui::Text("Rotation: %.2f, %.2f", m_rotation.x, m_rotation.y);
            ImGui::Text("Zoom: %.1f", m_zoom);
            
            if(ImGui::SliderInt("Subdivisions", &m_subdivisions, 0, 4)) {
                generateIcosahedron();
            }

            // Noise controls
            ImGui::Separator();
            ImGui::Text("Noise Terrain");
            bool noise_changed = false;
            noise_changed |= ImGui::SliderFloat("Amplitude", &m_noise_amplitude, 0.0f, 0.5f, "%.3f");
            noise_changed |= ImGui::SliderFloat("Frequency", &m_noise_frequency, 0.1f, 8.0f, "%.2f");
            noise_changed |= ImGui::SliderInt("Octaves", &m_noise_octaves, 1, 8);
            noise_changed |= ImGui::SliderFloat("Lacunarity", &m_noise_lacunarity, 1.5f, 3.0f, "%.2f");
            noise_changed |= ImGui::SliderFloat("Gain", &m_noise_gain, 0.2f, 0.8f, "%.2f");
            if(noise_changed) {
                // Re-apply terrain to current mesh
                applyNoiseTerrain(m_noise_amplitude, m_noise_frequency, m_noise_octaves, m_noise_lacunarity, m_noise_gain);
            }
            
            if(ImGui::Button("Reset View")) {
                m_rotation = glm::vec2(0.0f);
                m_zoom = 200.0f;
            }
        }
        ImGui::End();
    }
    
    void planet_visualizer::projectToScreen(const glm::vec3& worldPos, ImVec2& screenPos, const ImVec2& center, float scale)
    {
        // Simple orthographic projection (z-axis points out of screen)
        screenPos.x = center.x + worldPos.x * scale;
        screenPos.y = center.y - worldPos.y * scale; // flip Y for screen coordinates
    }

}