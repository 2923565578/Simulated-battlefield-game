#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in float aLayer;
layout(location = 3) in float aAO;
layout(location = 4) in vec3 aNormal;

uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec2 vUV;
out float vLayer;
out float vAO;
out vec3 vNormal;

void main() {
    vWorldPos = aPos;
    vUV = aUV;
    vLayer = aLayer;
    vAO = aAO;
    vNormal = aNormal;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
