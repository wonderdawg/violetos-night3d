#version 450
layout(location = 0) flat in vec3 paint;
layout(location = 0) out vec4 color;
void main() { color = vec4(paint, 1); }
