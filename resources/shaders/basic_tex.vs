#version 330 core
layout (location = 0) in vec3 a_pos;
layout (location = 1) in vec2 a_tex_coord;

out vec2 TexCoord;

uniform mat4 u_view_model;
uniform mat4 u_projection;

void main()
{
    gl_Position = u_projection * u_view_model * vec4(a_pos, 1.0);
    TexCoord = a_tex_coord;
}