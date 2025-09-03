#version 330 core

uniform sampler2D image;

in vec2 tex_coords;
in vec4 attr_color;

out vec4 color;

void main()
{
    color = attr_color * texture(image, tex_coords);
}
