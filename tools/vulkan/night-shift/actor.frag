#version 450
/* An actor's surface, or its trace through a wall. */
#include "frame.glsl"
#include "face.glsl"
#include "actor.glsl"
layout(location = 0) in vec3 paint;
layout(location = 1) in float h;
layout(location = 2) in vec2 at;
layout(location = 3) flat in ivec4 what;
layout(location = 4) flat in float code;
layout(location = 0) out vec4 color;
/* How high a door reaches in front of this pixel. The line of sight climbs one metre for every .943 along both axes. */
float box_top(int i, vec2 ground) {
  Box b = box[i];
  vec2 to = ground - b.at.xy, a = (vec2(-1, 1) - dot(to, b.x.xy)) * b.x.z, c = (vec2(-1, 1) - dot(to, b.z.xy)) * b.z.z;
  float first = max(max(min(a.x, a.y), min(c.x, c.y)), b.at.z), last = min(min(max(a.x, a.y), max(c.x, c.y)), b.at.w);
  return last > first ? (last + 4.) * 2048. : 0.;
}
void main() {
  float wall = float(texture(heights, at).r) * f.map.w, alpha = code;
  if (what.w != 0) {
    uint doors = actor[what.x].near.z;
    vec2 behind = ground(gl_FragCoord.xy);
    for (int i = 0; i < what.w; i++) wall = max(wall, box_top(int(doors >> (8 * i) & 255u), behind));
  }
  vec3 c = clamp(paint, 0., 1.);
  gl_FragDepth = .5 + .5 * h / TOP;
  if (h > wall || (what.z == 1 && wall > 8660.)) {
    if (what.y != 0) { /* cloth in flat steps; skin stays soft */
      float g = floor(c.g * 255.);
      c += (floor(g / 29. + 13.5 / 29.) * (29. * .53 / 255.) - g * (.53 / 255.)) * vec3(1, 1, .868);
    }
    if (h <= wall) c = mix(clamp(c, 0., 1.), vec3(57, 54, 51) / 255., .18);
  } else {
    if (what.z != 2 || wall <= 8660. || h <= 9080.) discard;
    c = mix(c, vec3(64, 61, 57) / 255., .23);
    alpha = GHOST / 255.;
    gl_FragDepth = .25 + .25 * wall / TOP; /* the same for all of them: the first one drawn stays, as in the reference */
  }
  color = vec4(c, alpha);
}
