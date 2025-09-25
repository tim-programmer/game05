#pragma once

#include <glm/glm.hpp>

namespace tr {

    glm::mat4 camera_create_ortho(float left, float right, float bottom, float top, float z_near, float z_far);

}
