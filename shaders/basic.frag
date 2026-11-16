#version 330 core
// Week 12: Blinn-Phong with multiple lights
//   - 1 directional light, up to MAX_POINT_LIGHTS point lights, 1 spot light (flashlight)
//   - specular strength / shininess come from the roughness map (G channel, texture unit 1)
// Keep this file ASCII-only: some GPU drivers reject non-ASCII characters.

#define MAX_POINT_LIGHTS 4   // must match MAX_POINT_LIGHTS in src/Light.h

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vTangent;

out vec4 FragColor;

// Material (room surfaces and exhibit models use the same struct)
struct Material {
    sampler2D diffuseMap;   // texture unit 0
    sampler2D roughnessMap; // texture unit 1, G channel: 0 = smooth, 1 = rough
    vec3 tint;              // multiplied with texture color
    // TODO(B, week 13): sampler2D normalMap;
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

uniform DirLight uDirLight;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int uNumPointLights;
uniform SpotLight uSpotLight;

// TODO(week 13): uniform sampler2D uShadowMap;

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

void main()
{
    vec3 albedo = texture(uMaterial.diffuseMap, vUV).rgb * uMaterial.tint;
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;   // double-sided exhibit models (culling disabled for them)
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
            vec3 radiance = uSpotLight.color * cone * attenuate(uSpotLight.attenuation, d);
            color += blinnPhong(N, V, L, radiance, albedo, shininess, specStrength);
        }
    }

    FragColor = vec4(color, 1.0);
}
