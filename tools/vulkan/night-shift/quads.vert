#version 450
/* Doors, blood and the lift: loose parallelograms. */
#include "frame.glsl"
layout(std430, binding = 4) readonly buffer Quads { float q[]; }; /* VQuad of view.h */
layout(constant_id = 0) const int KEEP = 0; /* 1: for the actor picture, which needs only what can hide an actor or take ink */
layout(location = 0) out float h;
layout(location = 1) flat out vec4 paint; /* a: 1 where the building can hide it */
layout(location = 2) out vec3 mul;
layout(location = 3) out vec3 add;
layout(location = 4) out vec4 at; /* 0 to 1 over the screen; place in the picture of heights */
vec3 get(int i) { return vec3(q[i], q[i + 1], q[i + 2]); }
void main() {
  int n = (gl_VertexIndex >> 2) * 11;
  vec3 p = get(n);
  p += get(n + 3) * (gl_VertexIndex & 1) + get(n + 6) * (gl_VertexIndex >> 1 & 1);
  int place = floatBitsToInt(q[n + 10]);
  h = p.z;
  paint = vec4(rgb(floatBitsToUint(q[n + 9])), 1);
  grade_at(p.xy, mul, add);
  float z = p.z / TOP;
  bool lift = place == 2, dark = f.map.w == 0.;
  if (KEEP == 1) {
    paint.r = place == 1 ? 1. : THING / 255.;
    /* People stand out against a closed door unless actor.frag finds the door in front of them. In the lift, and for drops, height decides. */
    z = f.slots.w == 1 || place == 1 ? .5 + .5 * z : .25 * z;
    if (dark && !lift) p.xy = vec2(-9);
  } else if (dark) { /* the lift is drawn over the darkened floor, whatever stands there */
    z = lift ? .5 + .5 * z : .5 * z;
    if (lift) paint.a = 0.;
  }
  at = vec4(p.xy / SCREEN, p.xy * f.wall.xy + f.wall.zw);
  gl_Position = at_pixel(p.xy, z);
}
