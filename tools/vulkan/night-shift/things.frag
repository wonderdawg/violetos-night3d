#version 450
#include "frame.glsl"
#include "face.glsl"
layout(location = 0) in float h;
layout(location = 1) flat in vec4 paint;
layout(location = 4) in vec4 at;
layout(location = 0) out vec4 color;
void main() {
  if (h < float(texture(heights, at.zw).r) * f.map.w) discard;
  color = vec4(0, 0, 0, paint.r);
}
