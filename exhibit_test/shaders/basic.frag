#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

uniform sampler2D uDiffuse;
uniform int  uHasTexture;
uniform vec3 uBaseColor;
uniform vec3 uLightDir;    // direction the light travels (test directional light)
uniform vec3 uViewPos;

out vec4 FragColor;

void main() {
    vec3 base = (uHasTexture == 1) ? texture(uDiffuse, vUV).rgb : uBaseColor;
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    vec3 V = normalize(uViewPos - vWorldPos);
    vec3 H = normalize(L + V);

    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, H), 0.0), 32.0) * 0.25;
    vec3 color = base * (0.25 + 0.85 * diff) + vec3(spec);
    FragColor = vec4(color, 1.0);
}
