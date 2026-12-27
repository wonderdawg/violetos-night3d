#version 450
/* Where two beams cross, the reference stops at full brightness before it darkens the picture's edges. Blended as a minimum. */
layout(location = 1) in vec3 mul;
layout(location = 2) in vec3 add;
layout(location = 0) out vec4 color;
void main() { color = vec4(mul + add, 1); }
