#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace tr {

    glm::mat4 CameraCreateOrtho(float left, float top, float right, float bottom, float z_near, float z_far);

    class camera
    {
    public:
        camera() = default;
        explicit camera(float fov, float aspect, float near, float far)
            : m_fov(fov)
            , m_aspect(aspect)
            , m_near_clip(near)
            , m_far_clip(far)
        { }
        virtual ~camera() = default;

        glm::mat4 getViewMatrix() const;
        glm::mat4 getProjectionMatrix() const;

        constexpr void setOrtho(float left, float top, float right, float bottom, float z_near, float z_far) {
            m_proj_override = CameraCreateOrtho(left, top, right, bottom, z_near, z_far);
            m_use_proj_override = true;
        }

        void setTarget(float dx, float dy);
        constexpr void setTarget(const glm::vec3& target) { m_target = target; }
        constexpr glm::vec3 getTarget() const { return m_target; }

        constexpr void setDistance(float dist) { m_distance = dist; }
        constexpr float getDistance() const { return m_distance; }

        constexpr void setViewOverride(const glm::mat4& view) {
            m_view_override = view;
            m_use_view_override = true;
        }

        void processMouseDrag(float dx, float dy);
    private:
        glm::quat m_orientation{ 1.0f, 0.0f, 0.0f, 0.0f };
        float m_distance{ 5.0f };
        glm::vec3 m_target{ 0.0f };

        float m_fov{ 45.0f };
        float m_aspect{ 4.0f / 3.0f };
        float m_near_clip{ 0.1f };
        float m_far_clip{ 100.0f };

        bool m_use_proj_override{ false };
        glm::mat4 m_proj_override{ 1.0f };
        bool m_use_view_override{ false };
        glm::mat4 m_view_override{ 1.0f };
    };

}
