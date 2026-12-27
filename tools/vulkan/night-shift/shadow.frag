#version 450
#include "frame.glsl"
#include "face.glsl"
layout(location = 0) in vec2 off;
layout(location = 1) flat in vec3 paint;
layout(location = 2) flat in vec3 add;
layout(location = 4) in vec4 at;
layout(location = 0) out vec4 color;
void main() {
  float d = max(0., 1. - dot(off, off)), dark = float(texture(heights, at.zw).r) > 8400. ? 0. : paint.r * d * d;
  color = vec4(add * dark, dark); /* a hit's tint is not shaded */
}
