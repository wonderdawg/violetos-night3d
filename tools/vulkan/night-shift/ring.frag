#version 450
/* Two waves where a finger touched the floor. */
#include "frame.glsl"
#include "face.glsl"
layout(binding = 10) uniform sampler2D people;
layout(location = 0) in vec2 off;
layout(location = 0) out vec4 color;
void main() {
  int id = whose(texelFetch(people, ivec2(gl_FragCoord.xy), 0));
  float r = length((gl_FragCoord.xy - f.tap.xy) / vec2(1, .78));
  float a = max(f.ring.x * clamp(.5 + f.ring.z - abs(r - f.tap.z), 0., 1.), f.ring.y * clamp(.5 + f.ring.w - abs(r - f.tap.w), 0., 1.));
  color = vec4(1, 1, 1, (id == 0 || id >= GHOST) && height(gl_FragCoord.xy) >= 8000. ? a : 0.);
}
