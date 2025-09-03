#version 330 core
in vec2 tex_coords;
in vec4 instance_color;
out vec4 color;

uniform sampler2D image;

void main()
{
    color = instance_color * texture(image, tex_coords);
}
