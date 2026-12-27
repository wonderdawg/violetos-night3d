#version 450
/* The reference stops at full brightness before it darkens the picture's edges. Blended as a minimum. */
layout(location = 3) in vec3 most;
layout(location = 0) out vec4 color;
void main() { color = vec4(most, 1); }
