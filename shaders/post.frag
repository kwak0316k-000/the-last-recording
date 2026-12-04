#version 330 core
// Week 14 post-processing: old film look
//   order: chromatic aberration -> sepia -> film flicker -> vignette -> film grain
// Keep this file ASCII-only: some GPU drivers reject non-ASCII characters.

in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uScene;      // the scene rendered into the framebuffer texture
uniform vec2 uResolution;      // screen size in pixels
uniform float uTime;           // seconds, makes grain and flicker change every frame

uniform float uGrain;          // 0 = off
uniform float uGrainSize;      // grain cell size in pixels
uniform float uVignette;       // 0 = off
uniform float uVignetteRadius;
uniform float uVignetteSoftness;
uniform float uChromatic;      // 0 = off, color fringe offset at the screen corner
uniform float uSepia;          // 0 = off, 1 = full sepia
uniform float uFlicker;        // 0 = off, whole-screen brightness wobble

// cheap hash noise in [0,1)
float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    // ---- chromatic aberration: red and blue sampled slightly apart, stronger toward the edges ----
    vec2 fromCenter = vUV - 0.5;
    vec2 shift = fromCenter * uChromatic * 2.0;
    vec3 color;
    color.r = texture(uScene, vUV + shift).r;
    color.g = texture(uScene, vUV).g;
    color.b = texture(uScene, vUV - shift).b;

    // ---- sepia: classic sepia matrix, mixed by amount ----
    vec3 sepia = vec3(dot(color, vec3(0.393, 0.769, 0.189)),
                      dot(color, vec3(0.349, 0.686, 0.168)),
                      dot(color, vec3(0.272, 0.534, 0.131)));
    color = mix(color, min(sepia, vec3(1.0)), uSepia);

    // ---- film flicker: brightness changes a little, about 12 times per second ----
    float frame = floor(uTime * 12.0);
    color *= 1.0 + (hash(vec2(frame, 7.31)) - 0.5) * 2.0 * uFlicker;

    // ---- vignette: darken toward the edges (aspect corrected so it is round, not oval) ----
    vec2 v = fromCenter * vec2(uResolution.x / uResolution.y, 1.0);
    float dist = length(v);
    // 1 inside the radius, fading to 0 over "softness" (smoothstep needs edge0 < edge1)
    float vig = 1.0 - smoothstep(uVignetteRadius - uVignetteSoftness, uVignetteRadius, dist);
    color *= mix(1.0, vig, uVignette);

    // ---- film grain: new noise every frame, same strength in dark and bright areas ----
    vec2 cell = floor(gl_FragCoord.xy / max(uGrainSize, 1.0));
    float noise = hash(cell + fract(uTime * 37.0) * 113.0) - 0.5; // [-0.5, 0.5)
    color += noise * uGrain;

    FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
