#version 450
#include "frame.glsl"
#include "face.glsl"
layout(binding = 10) uniform sampler2D people;
layout(location = 0) in vec2 off;
layout(location = 1) flat in vec3 paint;
layout(location = 4) in vec4 at;
layout(location = 0) out vec4 color;
void main() {
  float t = dot(off, off), a = max(0., 1. - t), line = (1. - painted(gl_FragCoord.xy).a) * f.foot.w;
  a *= a / (1. + t * 12.);
  if (line > 0. && texture(people, at.xy).a == 0.) a *= 1. - line; /* the building's lines stay dark */
  color = vec4(paint * a, 0);
}
