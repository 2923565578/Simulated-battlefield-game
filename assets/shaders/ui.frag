#version 330 core

in vec2 vUV;
in vec4 vColor;
in float vLayer;
in float vUseTexture;

uniform sampler2DArray uAtlas;

out vec4 FragColor;

void main() {
    vec4 texel = texture(uAtlas, vec3(vUV, vLayer));
    vec4 tint = mix(vec4(1.0), texel, vUseTexture);
    FragColor = vColor * tint;
}
