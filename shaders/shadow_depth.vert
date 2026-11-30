#version 330 core
// Shadow depth pass: draw the scene from the flashlight's point of view.
// Only depth is written, so only the position attribute is needed.
layout(location = 0) in vec3 aPos;

uniform mat4 uModel;
uniform mat4 uLightSpace; // flashlight projection * view

void main()
{
    gl_Position = uLightSpace * uModel * vec4(aPos, 1.0);
}
