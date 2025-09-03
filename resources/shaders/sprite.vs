#version 330 core
layout (location = 0) in vec2 vtx;
layout (location = 1) in vec2 tex;
layout (location = 2) in vec4 a_color;

out vec2 tex_coords;
out vec4 attr_color;

uniform mat4 projection;

void main()
{
    tex_coords = tex;
    attr_color = a_color;
    gl_Position = projection * vec4(vtx, 0.0, 1.0);
}