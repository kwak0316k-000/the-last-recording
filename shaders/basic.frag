#version 330 core
// Week 12: Blinn-Phong with multiple lights
// Week 13 (B): normal mapping (normal map on texture unit 2, TBN from vertex tangent)
//   - 1 directional light, up to MAX_POINT_LIGHTS point lights, 1 spot light (flashlight)
//   - specular strength / shininess come from the roughness map (G channel, texture unit 1)
// Keep this file ASCII-only: some GPU drivers reject non-ASCII characters.

#define MAX_POINT_LIGHTS 4   // must match MAX_POINT_LIGHTS in src/Light.h

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vTangent;
in vec4 vLightSpacePos;

out vec4 FragColor;

// Material (room surfaces and exhibit models use the same struct)
struct Material {
    sampler2D diffuseMap;   // texture unit 0
    sampler2D roughnessMap; // texture unit 1, G channel: 0 = smooth, 1 = rough
    vec3 tint;              // multiplied with texture color
    sampler2D normalMap;    // texture unit 2, tangent-space normal (OpenGL convention, +Y up)
};

struct DirLight {
    bool enabled;
    vec3 direction;   // direction the light travels
    vec3 color;       // color * intensity
};

struct PointLight {
    vec3 position;
    vec3 color;       // color * intensity
    vec3 attenuation; // (constant, linear, quadratic)
    float range;      // light fades smoothly to exactly 0 at this distance
};

struct SpotLight {
    bool enabled;
    vec3 position;
    vec3 direction;   // direction the light points
    vec3 color;       // color * intensity
    float cosInner;   // cos(inner angle): full brightness inside
    float cosOuter;   // cos(outer angle): zero outside, smooth between
    vec3 attenuation; // (constant, linear, quadratic)
};

uniform Material uMaterial;
uniform vec3 uAmbient;   // ambient (color * strength)
uniform vec3 uViewPos;   // camera position (for specular)
uniform bool uUseNormalMap;      // ImGui toggle (Debug > Effects)
uniform float uNormalStrength;   // 0 = flat, 1 = as authored, >1 = exaggerated

uniform DirLight uDirLight;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int uNumPointLights;
uniform SpotLight uSpotLight;

// Week 13: flashlight shadow map (texture unit 3)
uniform sampler2D uShadowMap;
uniform bool uShadowsEnabled;
uniform float uShadowBiasMin;  // bias when the surface faces the light
uniform float uShadowBiasMax;  // bias at grazing angles (slope-scaled, fights shadow acne)
uniform int uPcfRadius;        // 0 = hard shadow, 1 = 3x3, 2 = 5x5 samples

// 1.0 = lit by the flashlight, 0.0 = fully in shadow
float flashlightShadow(vec3 N, vec3 L)
{
    if (!uShadowsEnabled) return 1.0;
    vec3 p = vLightSpacePos.xyz / vLightSpacePos.w; // perspective divide (spot light uses perspective)
    p = p * 0.5 + 0.5;                              // [-1,1] -> [0,1] texture / depth range
    if (p.z > 1.0) return 1.0;                      // beyond the far plane: no shadow

    float bias = max(uShadowBiasMax * (1.0 - dot(N, L)), uShadowBiasMin);
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    float lit = 0.0;
    int count = 0;
    // PCF: compare with neighbouring texels and average -> soft shadow edge
    for (int x = -uPcfRadius; x <= uPcfRadius; ++x)
        for (int y = -uPcfRadius; y <= uPcfRadius; ++y) {
            float closest = texture(uShadowMap, p.xy + vec2(x, y) * texel).r;
            lit += (p.z - bias > closest) ? 0.0 : 1.0;
            ++count;
        }
    return lit / float(count);
}

// Blinn-Phong for one light.
//   L = direction from surface to light, radiance = light color reaching the surface
vec3 blinnPhong(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float shininess, float specStrength)
{
    float diff = max(dot(N, L), 0.0);
    vec3 H = normalize(L + V); // half vector (Blinn)
    float spec = (diff > 0.0) ? pow(max(dot(N, H), 0.0), shininess) * specStrength : 0.0;
    return radiance * (albedo * diff + vec3(spec));
}

float attenuate(vec3 att, float d)
{
    return 1.0 / (att.x + att.y * d + att.z * d * d);
}

// Normal mapping: bend the surface normal N with the normal map.
//   T = tangent (direction of increasing u), B = bitangent (direction of increasing v), N = normal
//   The map stores a direction in this TBN space; TBN * n moves it to world space.
//   B is cross(N, T); its sign comes from screen-space UV derivatives so that
//   mirrored UVs (common in downloaded models) are not lit upside down.
vec3 applyNormalMap(vec3 N)
{
    vec3 T = vTangent - N * dot(N, vTangent);   // keep T perpendicular to N (Gram-Schmidt)
    if (dot(T, T) < 1e-8) return N;              // no usable tangent
    T = normalize(T);
    vec3 B = cross(N, T);

    // actual direction of +v on screen
    vec3 dp1 = dFdx(vWorldPos), dp2 = dFdy(vWorldPos);
    vec2 duv1 = dFdx(vUV), duv2 = dFdy(vUV);
    vec3 dpdv = dp2 * duv1.x - dp1 * duv2.x;
    float det = duv1.x * duv2.y - duv2.x * duv1.y;
    if (dot(dpdv, B) * det < 0.0) B = -B;

    vec3 n = texture(uMaterial.normalMap, vUV).rgb * 2.0 - 1.0; // [0,1] -> [-1,1]
    n.xy *= uNormalStrength;
    return normalize(mat3(T, B, N) * n);
}

void main()
{
    vec3 albedo = texture(uMaterial.diffuseMap, vUV).rgb * uMaterial.tint;
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;   // double-sided exhibit models (culling disabled for them)
    vec3 Ngeo = N;                 // geometric normal (shadow bias uses this, not the bumpy one)
    if (uUseNormalMap) N = applyNormalMap(N);
    vec3 V = normalize(uViewPos - vWorldPos);

    // roughness -> highlight shape: smooth = small sharp strong highlight, rough = wide weak one
    float rough = texture(uMaterial.roughnessMap, vUV).g;
    float shininess = mix(96.0, 4.0, rough);
    float specStrength = (1.0 - rough) * 0.9;

    vec3 color = uAmbient * albedo;

    // directional light
    if (uDirLight.enabled) {
        vec3 L = normalize(-uDirLight.direction);
        color += blinnPhong(N, V, L, uDirLight.color, albedo, shininess, specStrength);
    }

    // point lights (corridor bulb)
    for (int i = 0; i < uNumPointLights; ++i) {
        vec3 toLight = uPointLights[i].position - vWorldPos;
        float d = length(toLight);
        vec3 L = toLight / d;
        // smooth range cutoff: 1 near the light, exactly 0 at range (less light leaking through walls)
        float w = clamp(1.0 - pow(d / uPointLights[i].range, 4.0), 0.0, 1.0);
        vec3 radiance = uPointLights[i].color * attenuate(uPointLights[i].attenuation, d) * w * w;
        color += blinnPhong(N, V, L, radiance, albedo, shininess, specStrength);
    }

    // spot light (flashlight): soft edge between inner and outer cone
    if (uSpotLight.enabled) {
        vec3 toLight = uSpotLight.position - vWorldPos;
        float d = length(toLight);
        vec3 L = toLight / d;
        float theta = dot(-L, normalize(uSpotLight.direction));
        float cone = clamp((theta - uSpotLight.cosOuter) / (uSpotLight.cosInner - uSpotLight.cosOuter), 0.0, 1.0);
        if (cone > 0.0) {
            float shadow = flashlightShadow(Ngeo, L);
            vec3 radiance = uSpotLight.color * cone * attenuate(uSpotLight.attenuation, d) * shadow;
            color += blinnPhong(N, V, L, radiance, albedo, shininess, specStrength);
        }
    }

    FragColor = vec4(color, 1.0);
}
