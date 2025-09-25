#include <spdlog/spdlog.h>

#include <glm/ext.hpp>

#include "tr_camera.h"
#include "core_util.h"

namespace tr {

glm::mat4 camera_create_ortho(float left, float right, float bottom, float top, float z_near, float z_far)
{
    if(core::are_equal(z_near, z_far)) {
        spdlog::critical("camera_create_ortho_off_center near and far are equal, would divide by zero.");
        throw std::runtime_error("");
    }

    if(core::are_equal(top, bottom)) {
        spdlog::critical("camera_create_ortho_off_center top and bottom are equal, would divide by zero.");
        throw std::runtime_error("");
    }

    if(core::are_equal(right, left)) {
        spdlog::critical("camera_create_ortho_off_center right and left are equal, would divide by zero.");
        throw std::runtime_error("");
    }

    return glm::ortho(left, right, bottom, top, z_near, z_far);
}

}
