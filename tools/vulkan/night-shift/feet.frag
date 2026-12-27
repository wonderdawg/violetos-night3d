#version 450
/* People are drawn one after another, so the shadow of one falls on the feet of those before. */
#include "frame.glsl"
#include "face.glsl"
layout(binding = 10) uniform sampler2D people;
layout(binding = 11) uniform sampler2D depths;
layout(location = 0) in vec2 off;
layout(location = 1) flat in vec3 paint; /* strength, whose shadow */
layout(location = 2) flat in vec3 add;
layout(location = 4) in vec4 at;
layout(location = 0) out vec4 color;
void main() {
  int id = whose(texture(people, at.xy));
  float d = max(0., 1. - dot(off, off));
  bool foot = id < GHOST && id > int(paint.g) && surface(texture(depths, at.xy).r, 0.) <= 8400.;
  float dark = foot ? paint.r * d * d : 0.;
  color = vec4(add * dark, dark);
}
