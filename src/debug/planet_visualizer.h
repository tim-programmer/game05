#pragma once

#include <vector>
#include <glm/glm.hpp>
#include <imgui.h>

namespace debug {

    struct Vertex {
        glm::vec3 position;
        glm::vec3 normal;
    };

    class planet_visualizer
    {
        public:
            planet_visualizer() = default;
            ~planet_visualizer() = default;
            
            void init();
            void onRender();
            void onUpdate(float delta);
            constexpr bool shown() const { return m_shown; }
            void setShown(bool en = true) { m_shown = en; }
        private:
            void generateIcosahedron();
            void projectToScreen(const glm::vec3& worldPos, ImVec2& screenPos, const ImVec2& center, float scale);
            void subdivideMesh(int levels);
            void applyNoiseTerrain(float amplitude, float frequency, int octaves, float lacunarity, float gain);
            
            bool m_shown{ false };
            
            // Mesh data
            std::vector<Vertex> m_vertices;
            std::vector<unsigned int> m_indices;
            
            // Camera and rotation
            glm::vec2 m_rotation{ 0.0f, 0.0f }; // x = yaw, y = pitch
            ImVec2 m_last_mouse_pos{ 0.0f, 0.0f };
            bool m_is_rotating{ false };
            float m_zoom{ 200.0f };
            
            // Settings
            int m_subdivisions{ 0 };
            // Noise settings
            float m_noise_amplitude{ 0.1f }; // relative to unit radius
            float m_noise_frequency{ 2.0f };
            int m_noise_octaves{ 4 };
            float m_noise_lacunarity{ 2.0f };
            float m_noise_gain{ 0.5f };
    };

} // namespace debug