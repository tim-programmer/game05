#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec4 aVertexColor;

out vec2 interpolatedTexCoord;
out vec4 interpolatedColor;

uniform mat4 model;
uniform mat4 projection;

void main()
{
    interpolatedColor = aVertexColor;
    interpolatedTexCoord = aTexCoord;
    gl_Position = projection * model * vec4(aPos, 0.0, 1.0);
}