#version 450
/* Soft shadows, glows and the tap's rings: a square around a point. */
#include "frame.glsl"
#include "face.glsl"
layout(std430, binding = 9) readonly buffer Discs { vec4 disc[]; }; /* centre and half size; colour and the height that hides it */
layout(binding = 11) uniform sampler2D depths;
layout(constant_id = 0) const int GLOW = 0; /* 1: a glow; 2: where it must stop at full brightness */
layout(location = 0) out vec2 off;
layout(location = 1) flat out vec3 paint;
layout(location = 2) flat out vec3 add;
layout(location = 3) out vec3 most;
layout(location = 4) out vec4 at; /* 0 to 1 over the screen; place in the picture of heights */
void main() {
  int n = (gl_VertexIndex >> 2) * 2;
  vec4 d = disc[n], c = disc[n + 1];
  off = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1 & 1) * 2. - 1.;
  paint = c.rgb;
  vec3 mul;
  grade_at(d.xy, mul, add);
  if (GLOW != 0) {
    paint *= mul;
    float z = texelFetch(depths, clamp(ivec2(d.xy), ivec2(0), ivec2(SCREEN) - 1), 0).r;
    if (surface(z, height(d.xy + .5)) > c.a) d.zw = vec2(0);
  }
  if (GLOW == 2) {
    vec3 a, b;
    grade_at(d.xy + off * d.zw, a, b);
    most = a + b;
  }
  vec2 p = d.xy + .5 + off * d.zw;
  at = vec4(p / SCREEN, p * f.wall.xy + f.wall.zw);
  gl_Position = at_pixel(p, 0);
}
