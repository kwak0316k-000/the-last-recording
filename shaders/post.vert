#version 330 core
// Full-screen triangle generated from gl_VertexID (no vertex buffer needed).
//   vertex 0: (-1,-1)  vertex 1: (3,-1)  vertex 2: (-1,3)
//   The triangle is larger than the screen; the part outside is clipped,
//   so the visible part covers the whole screen exactly once.
out vec2 vUV;

void main()
{
    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUV = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
