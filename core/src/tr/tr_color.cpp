#include <algorithm>

#include "tr_color.h"

glm::u8vec4 hsv_to_rgb(const hsv& hsv)
{
    return hsv_to_rgb(hsv.hue, hsv.saturation, hsv.value);
}

glm::u8vec4 hsv_to_rgb(double hue, double saturation, double value)
{
	double r{ 0 };
    double g{ 0 };
    double b{ 0 };

	if(core::are_equal<double>(saturation, 0))
	{
		r = g = b = value;
	}
	else
	{
		if(core::are_equal<double>(hue, 360.0)) {
			hue = 0;
        } else {
			hue /= 60.0;
        }

		const int hue_int{ static_cast<int>(trunc(hue)) };
		double f = hue - hue_int;

		double p = value * (1.0 - saturation);
		double q = value * (1.0 - (saturation * f));
		double t = value * (1.0 - (saturation * (1.0 - f)));

		switch(hue_int)
		{
		case 0:
			r = value;
			g = t;
			b = p;
			break;

		case 1:
			r = q;
			g = value;
			b = p;
			break;

		case 2:
			r = p;
			g = value;
			b = t;
			break;

		case 3:
			r = p;
			g = q;
			b = value;
			break;

		case 4:
			r = t;
			g = p;
			b = value;
			break;

		default:
			r = value;
			g = p;
			b = q;
			break;
		}

	}

	return glm::u8vec4(std::clamp<unsigned char>(r * 255, 0, 255), std::clamp<unsigned char>(g * 255, 0, 255), std::clamp<unsigned char>(b * 255, 0, 255), 255);
}
