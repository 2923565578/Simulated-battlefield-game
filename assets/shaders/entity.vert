#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in float aLayer;
layout(location = 4) in vec3 aTint;

uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out float vLayer;
out vec3 vTint;

void main() {
    vWorldPos = aPos;
    vNormal = aNormal;
    vUV = aUV;
    vLayer = aLayer;
    vTint = aTint;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
