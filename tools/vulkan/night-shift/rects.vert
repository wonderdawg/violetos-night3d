#version 450
/* Screen rectangles: lettering, and the cells where actors are. */
#include "frame.glsl"
layout(std430, binding = 5) readonly buffer Rects { uint rect[]; }; /* VRect of view.h: two corners, colour */
layout(location = 0) flat out vec3 paint;
layout(location = 1) out vec3 mul;
layout(location = 2) out vec3 add;
layout(location = 3) out vec2 at; /* 0 to 1 over the screen */
void main() {
  int n = (gl_VertexIndex >> 2) * 3;
  uint a = rect[n], b = rect[n + 1];
  vec2 p = vec2((gl_VertexIndex & 1) == 0 ? a & 0xffffu : b & 0xffffu, (gl_VertexIndex & 2) == 0 ? a >> 16 : b >> 16);
  paint = rgb(rect[n + 2]);
  grade_at(p, mul, add);
  at = p / SCREEN;
  gl_Position = at_pixel(p, 0);
}
