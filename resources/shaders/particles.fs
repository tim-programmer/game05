#version 330 core
uniform sampler2D uTexture;
in vec4 fragColor;
out vec4 FragColor;
in vec2 texCoords;

void main() {
    // vec2 uv = gl_PointCoord;
    vec4 texColor = texture(uTexture, texCoords);

    // Optional: fade at the edge for roundness
    // float dist = length(texCoords - vec2(0.5));
    // float alpha = 1.0 - smoothstep(0.48, 0.5, dist);

    FragColor = texColor /* * alpha */ * fragColor;
    // if (FragColor.a < 0.01) discard;
}