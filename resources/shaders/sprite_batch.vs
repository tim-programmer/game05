#version 330 core
layout (location = 0) in vec2 a_vtx;
layout (location = 1) in vec2 a_tex;
layout (location = 2) in mat4 a_instance_model;
layout (location = 6) in vec4 a_instance_color;
layout (location = 7) in vec4 a_instance_texcoords;

out vec2 tex_coords;
out vec4 instance_color;

uniform mat4 projection;

void main()
{
    tex_coords = a_instance_texcoords.xy + a_tex * a_instance_texcoords.zw;
    instance_color = a_instance_color;
    gl_Position = projection * a_instance_model * vec4(a_vtx, 0.0, 1.0);
}