#version 330 core

in vec2 vNdc;

uniform vec3 uCameraPos;
uniform vec3 uForward;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uZenith;
uniform vec3 uHorizon;
uniform float uTanHalfFov;
uniform float uAspect;
uniform float uTime;

out vec4 FragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm2(vec2 p) {
    float sum = 0.0;
    float amplitude = 0.5;
    for (int i = 0; i < 4; ++i) {
        sum += valueNoise(p) * amplitude;
        p *= 2.03;
        amplitude *= 0.5;
    }
    return sum;
}

void main() {
    vec3 dir = normalize(uForward
                         + uRight * (vNdc.x * uTanHalfFov * uAspect)
                         + uUp * (vNdc.y * uTanHalfFov));

    float height = clamp(dir.y, -1.0, 1.0);
    float t = pow(clamp(height * 1.15, 0.0, 1.0), 0.62);
    vec3 color = mix(uHorizon, uZenith, t);
    color = mix(color * 0.78, color, smoothstep(-0.45, 0.06, height));

    float sunAmount = max(dot(dir, normalize(uSunDir)), 0.0);
    color += uSunColor * (pow(sunAmount, 900.0) * 2.6 + pow(sunAmount, 28.0) * 0.16);

    if (dir.y > 0.02) {
        float travel = (140.0 - uCameraPos.y) / dir.y;
        vec2 cloudPos = uCameraPos.xz + dir.xz * travel;
        float pattern = fbm2(cloudPos * 0.010 + vec2(uTime * 0.004, uTime * 0.002));
        float cloud = smoothstep(0.50, 0.78, pattern) * smoothstep(0.02, 0.14, dir.y);

        float day = smoothstep(-0.05, 0.25, uSunDir.y);
        vec3 cloudColor = mix(vec3(0.10, 0.12, 0.18), vec3(1.0), day);
        color = mix(color, cloudColor, cloud * 0.62);
    }

    float night = 1.0 - smoothstep(0.0, 0.30, uSunDir.y);
    float starHash = fract(sin(dot(floor(dir * 420.0), vec3(12.9898, 78.233, 37.719))) * 43758.5453);
    float star = step(0.9986, starHash) * night * smoothstep(0.02, 0.25, height);
    color += vec3(star) * 0.9;

    FragColor = vec4(color, 1.0);
}
