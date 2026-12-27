#version 450
/* Outlines, found from the four neighbours. Those of the building are already in its tiles. */
#include "frame.glsl"
#include "face.glsl"
#include "grain.glsl"
layout(binding = 10) uniform sampler2D people;
layout(binding = 11) uniform sampler2D depths;
layout(location = 1) in vec3 mul;
layout(location = 2) in vec3 add;
layout(location = 3) in vec2 at;
layout(location = 0) out vec4 color;
const int BLOODIED = 241; /* the agent under flying blood: his part is not known, and the depth is the drop's */
int code(vec2 to) {
  vec4 a = texture(people, at + to / SCREEN);
  int c = int(a.a * 255. + .5);
  return c == DROP ? whose(a) == 1 ? BLOODIED : THING : c;
}
int actor(int code) { code &= 15; return code > 12 ? 0 : code; }
ivec4 actor(ivec4 code) { code &= 15; return code * ivec4(lessThan(code, ivec4(13))); }
void main() {
  /* Two reads of four pixels: the last of the first and the first of the second are this one. */
  vec4 first = textureGather(people, at - .5 / SCREEN, 3), last = textureGather(people, at + .5 / SCREEN, 3);
  color = vec4(0);
  if (f.slots.z == 0 && dot(first + last, vec4(1)) == 0.) return; /* nobody near */
  ivec4 before = ivec4(first * 255. + .5), after = ivec4(last * 255. + .5);
  ivec4 by = ivec4(after.zx, before.xz); /* right, below, left, above */
  int c = after.w, s = f.slots.z;
  if (c == DROP || any(equal(by, ivec4(DROP)))) { c = code(vec2(0)); by = ivec4(code(vec2(1, 0)), code(vec2(0, 1)), code(vec2(-1, 0)), code(vec2(0, -1))); }
  int id = actor(c);
  ivec4 ids = actor(by);
  float pen = 0., white = 0.;
  bool thing = id == 0 && (c & 15) >= GHOST;
  if (id != 0 ? ids.x != id || ids.y != id : (ids.x | ids.y) != 0) pen = id != 0 ? 245. : 203.;
  else if (id != 0 ? ids.z != id || ids.w != id : (ids.z | ids.w) != 0) pen = id != 0 ? 71. : 55.;
  else if (thing || (id != 0 && c != BLOODIED && by.x != BLOODIED && by.y != BLOODIED)) {
    vec4 z = textureGather(depths, at + .5 / SCREEN);
    float wall = thing ? height(gl_FragCoord.xy) : 0., h = surface(z.w, wall);
    float right = h - surface(z.z, thing && z.z == 0. ? height(gl_FragCoord.xy + vec2(1, 0)) : 0.), down = h - surface(z.x, thing && z.x == 0. ? height(gl_FragCoord.xy + vec2(0, 1)) : 0.);
    if (id != 0) pen = right > 221. || down > 251. || right < -269. || down < -290. ? 186. : c != by.x || c != by.y ? 85. : 0.;
    else if (h >= 8690. && ((c & 15) == THING || h > wall + 9.)) pen = right > 230. || down > 251. ? 194. : right > 105. || down > 103. ? 132. : 0.;
  }
  if (pen == 0. && s == 0) return;
  pen *= 231. / 65536.;
  vec3 ink = graded(INK, mul, add, at);
  if (s != 0) { /* one pixel of white around whoever is selected */
    if (id == s) ink += .096 * f.extra.x;
    else if (id == 0) {
      if (any(equal(ids, ivec4(s)))) white = f.extra.x;
      else if (actor(code(vec2(-1, -1))) == s || actor(code(vec2(1, 1))) == s || actor(code(vec2(1, -1))) == s || actor(code(vec2(-1, 1))) == s) white = .43 * f.extra.x;
    }
  }
  pen *= 1. - white;
  color = vec4(ink * pen + white, pen + white);
}
