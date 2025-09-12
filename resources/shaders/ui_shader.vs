#version 330 core
layout (location = 0) in vec3 a_pos;
layout (location = 1) in vec2 a_tex_coord;

uniform mat4 projection;
uniform mat4 model_view;

out vec2 TexCoord;

void main()
{
    gl_Position = projection * model_view * vec4(a_pos, 1.0);
    TexCoord = a_tex_coord;
}