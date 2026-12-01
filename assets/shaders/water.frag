#version 330 core

in vec3 vWorldPos;
in vec2 vUV;
in float vLayer;
in float vAO;
in vec3 vNormal;

uniform sampler2DArray uAtlas;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uAmbient;
uniform vec3 uFogColor;
uniform vec3 uCameraPos;
uniform float uFogStart;
uniform float uFogEnd;
uniform float uTime;

out vec4 FragColor;

void main() {
    vec2 uv = vUV;
    if (abs(vNormal.y) > 0.5) {
        uv += vec2(sin(vWorldPos.x * 0.7 + uTime * 0.8) * 0.015,
                   uTime * 0.03);
    }

    vec4 texel = texture(uAtlas, vec3(uv, vLayer));

    float ndl = max(dot(normalize(vNormal), normalize(uSunDir)), 0.0);
    float sky = 0.75 + 0.25 * clamp(vNormal.y, 0.0, 1.0);
    vec3 light = uAmbient * sky + uSunColor * (0.55 + 0.45 * ndl);
    vec3 color = texel.rgb * light * 1.05;

    vec3 viewDir = normalize(uCameraPos - vWorldPos);
    vec3 halfDir = normalize(normalize(uSunDir) + viewDir);
    float specular = pow(max(dot(normalize(vNormal), halfDir), 0.0), 64.0) * 0.55;
    color += uSunColor * specular;

    float distanceToCamera = length(vWorldPos - uCameraPos);
    float fog = clamp((distanceToCamera - uFogStart) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0);
    color = mix(color, uFogColor, fog);

    FragColor = vec4(color, 0.74);
}
