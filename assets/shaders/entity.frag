#version 330 core

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vLayer;
in vec3 vTint;

uniform sampler2DArray uAtlas;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uAmbient;
uniform vec3 uFogColor;
uniform vec3 uCameraPos;
uniform float uFogStart;
uniform float uFogEnd;

out vec4 FragColor;

void main() {
    vec4 texel = texture(uAtlas, vec3(vUV, vLayer));

    vec3 normal = normalize(vNormal);
    float ndl = max(dot(normal, normalize(uSunDir)), 0.0);
    float sky = 0.72 + 0.28 * clamp(normal.y, 0.0, 1.0);
    vec3 light = uAmbient * sky + uSunColor * ndl;

    vec3 color = texel.rgb * vTint * light;

    float distanceToCamera = length(vWorldPos - uCameraPos);
    float fog = clamp((distanceToCamera - uFogStart) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0);
    color = mix(color, uFogColor, fog);

    FragColor = vec4(color, 1.0);
}
