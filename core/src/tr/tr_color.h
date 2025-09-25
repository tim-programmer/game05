#pragma once

#include <glm/glm.hpp>

#include "core_util.h"

struct hsv
{
	/// @brief  Hue, expected values are 0-360. 360 is treated as 0.
	double hue;
    /// @brief saturation, expected range 0-1
	double saturation;
    /// @brief value, expected range 0-1
	double value;
};

glm::u8vec4 hsv_to_rgb(const hsv& hsv);
glm::u8vec4 hsv_to_rgb(double hue, double saturation, double value);
