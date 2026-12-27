#version 450
/* The relief table in Command lights its own room. */
#include "frame.glsl"
#include "face.glsl"
layout(location = 1) in vec3 mul;
layout(location = 0) out vec4 color;
void main() {
  vec4 paint = painted(gl_FragCoord.xy);
  float h = height(gl_FragCoord.xy) / 2048. - 4.;
  vec2 at = ground(gl_FragCoord.xy - .5) + h * EV / EL * SQ - vec2(4.91, 4.47), d = abs(at);
  float a = clamp(1. - .1024 * d.x * d.x - .139876 * d.y * d.y, 0., 1.);
  a = a * a * .236 + (h > 1. && d.x < 1.14 && d.y < .71 ? .46 : 0.);
  if (d.x > 3.2 || d.y > 2.93 || at.y > 2.2) a = 0.;
  color = vec4(paint.rgb * (vec3(.82, 1, 1.06) / vec3(TORCH_R, TORCH_G, TORCH_B)) * (a * paint.a) * mul * f.cam.w, 0);
}
