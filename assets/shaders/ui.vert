#version 330 core

layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aColor;
layout(location = 3) in float aLayer;
layout(location = 4) in float aUseTexture;

uniform mat4 uProjection;

out vec2 vUV;
out vec4 vColor;
out float vLayer;
out float vUseTexture;

void main() {
    vUV = aUV;
    vColor = aColor;
    vLayer = aLayer;
    vUseTexture = aUseTexture;
    gl_Position = uProjection * vec4(aPos, 0.0, 1.0);
}
