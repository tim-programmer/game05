#include <spdlog/spdlog.h>

#include <glm/ext.hpp>

#include "tr_camera.h"
#include "core_util.h"

namespace tr {
    constexpr float sensitivity = 0.005f;

    glm::mat4 camera::getViewMatrix() const
    {
        if(m_use_view_override) {
            return m_view_override;
        }
        glm::mat4 rot = glm::mat4_cast(m_orientation);
        glm::vec3 cam_pos = m_target + glm::vec3(rot * glm::vec4(0, 0, m_distance, 1));
        return glm::lookAt(cam_pos, m_target, glm::vec3(0, -1, 0));
    }

    glm::mat4 camera::getProjectionMatrix() const
    {
        if(m_use_proj_override) {
            return m_proj_override;
        }
        return glm::perspective(glm::radians(m_fov), m_aspect, m_near_clip, m_far_clip);
    }

    void camera::processMouseDrag(float dx, float dy)
    {
        float yaw = dx * sensitivity;
        float pitch = dy * sensitivity;

        glm::quat qyaw = glm::angleAxis(-yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::quat qpitch = glm::angleAxis(-pitch, glm::vec3(1.0f, 0.0f, 0.0f));

        m_orientation = glm::normalize(qyaw * m_orientation * qpitch);
        m_use_proj_override = false;
        m_use_view_override = false;
    }

    void camera::setTarget(float dx, float dy) 
    { 
        m_target.x += -dx * sensitivity; 
        m_target.y += +dy * sensitivity;
    }

    glm::mat4 CameraCreateOrtho(float left, float top, float right, float bottom, float z_near, float z_far)
    {
        if(core::are_equal(z_near, z_far)) {
            log_throw("CameraCreateOrtho near and far are equal, would divide by zero.");
        }

        if(core::are_equal(top, bottom)) {
            log_throw("CameraCreateOrtho top and bottom are equal, would divide by zero.");
        }

        if(core::are_equal(right, left)) {
            log_throw("CameraCreateOrtho right and left are equal, would divide by zero.");
        }

        return glm::ortho(left, right, bottom, top, z_near, z_far);
    }

}
