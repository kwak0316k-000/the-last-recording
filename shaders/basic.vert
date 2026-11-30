#version 330 core
// Vertex layout matches struct Vertex in src/Mesh.h
// (keep shader files ASCII-only: some GPU drivers reject non-ASCII characters)
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aTangent;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform mat3 uNormalMatrix; // transpose(inverse(mat3(uModel)))
uniform mat4 uLightSpace;   // flashlight projection * view (week 13 shadows)

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec3 vTangent; // for TBN matrix in normal mapping (week 13)
out vec4 vLightSpacePos; // position seen from the flashlight (shadow lookup)

void main()
{
    vec4 world = uModel * vec4(aPos, 1.0);
    vWorldPos = world.xyz;
    vNormal = normalize(uNormalMatrix * aNormal);
    vTangent = normalize(mat3(uModel) * aTangent);
    vUV = aUV;
    vLightSpacePos = uLightSpace * world;
    gl_Position = uProj * uView * world;
}
