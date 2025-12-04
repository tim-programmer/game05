#version 330 core
layout (location = 0) in vec3 inPosition;       // per-vertex
layout (location = 1) in vec2 inTexture;        // per-vertex
layout (location = 2) in vec3 particlePosition; // per-instance
layout (location = 3) in vec4 particleColor;    // per-instance
layout (location = 4) in vec2 particleSize;     // per-instance

uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;
out vec4 fragColor;
out vec2 texCoords;

void main() {
    vec3 right = vec3(viewMatrix[0][0], viewMatrix[1][0], viewMatrix[2][0]);
    vec3 up = vec3(viewMatrix[0][1], viewMatrix[1][1], viewMatrix[2][1]);

    vec3 worldPos = particlePosition
                  + (right * (inPosition.x * particleSize.x))
                  + (up * (inPosition.y * particleSize.y));

    gl_Position = projectionMatrix * viewMatrix * vec4(worldPos, 1.0);
    fragColor = particleColor;
    texCoords = inTexture;
}