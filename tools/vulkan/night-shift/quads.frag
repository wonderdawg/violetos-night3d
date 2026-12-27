#version 450
#include "frame.glsl"
#include "face.glsl"
#include "grain.glsl"
layout(location = 0) in float h;
layout(location = 1) flat in vec4 paint;
layout(location = 2) in vec3 mul;
layout(location = 3) in vec3 add;
layout(location = 4) in vec4 at;
layout(location = 0) out vec4 color;
void main() { color = vec4(graded(paint.rgb, mul, add, at.xy), h >= float(texture(heights, at.zw).r) * paint.a ? 1 : 0); }
