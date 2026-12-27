#version 450
/* The actors, from their own picture. */
#include "frame.glsl"
#include "face.glsl"
#include "grain.glsl"
layout(binding = 10) uniform sampler2D people;
layout(location = 1) in vec3 mul;
layout(location = 2) in vec3 add;
layout(location = 3) in vec2 at;
layout(location = 0) out vec4 color;
void main() {
  vec4 a = texture(people, at);
  int id = whose(a);
  if (id == 1 && a.a == 1.) a.rgb = mix(a.rgb, vec3(57, 54, 51) / 255., .18); /* behind flying blood */
  a.rgb = graded(a.rgb, mul, add, at);
  if (id == f.slots.z) a.rgb = a.rgb * (1. + .121 * f.extra.x) + .096 * f.extra.x;
  color = vec4(a.rgb, id == 0 || id == THING ? 0. : id == GHOST ? .29 : 1.);
}
