#version 330 core
// Week 11: ambient + temporary directional light (Lambert diffuse)
// Week 12: extend to Blinn-Phong + flashlight (spotlight) + corridor bulb (point light)

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vTangent;

out vec4 FragColor;

// Material (exhibit models use the same struct)
struct Material {
    sampler2D diffuseMap; // texture unit 0
    vec3 tint;            // multiplied with texture color
    // TODO(week 12): sampler2D roughnessMap;
    // TODO(B, week 13): sampler2D normalMap;
};

struct DirLight {
    bool enabled;
    vec3 direction; // direction the light travels
    vec3 color;     // color * intensity
};

uniform Material uMaterial;
uniform DirLight uDirLight;
uniform vec3 uAmbient;  // ambient (color * strength)
uniform vec3 uViewPos;  // for specular in week 12

// TODO(week 12): uniform SpotLight uFlashlight;  uniform PointLight uBulb;
// TODO(week 13): uniform sampler2D uShadowMap;

void main()
{
    vec3 albedo = texture(uMaterial.diffuseMap, vUV).rgb * uMaterial.tint;
    vec3 N = normalize(vNormal);

    vec3 light = uAmbient;
    if (uDirLight.enabled) {
        vec3 L = normalize(-uDirLight.direction);
        light += uDirLight.color * max(dot(N, L), 0.0);
    }

    FragColor = vec4(albedo * light, 1.0);
}
