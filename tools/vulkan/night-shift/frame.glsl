/* Data and arithmetic every shader shares. Heights are in 1/2048 m above -4 m. Colours are 0 to 1. */
#extension GL_GOOGLE_include_directive : require
#include "shared.h"
layout(std140, binding = 0) uniform Frame {
  vec4 map;    /* texel = pixel * x + yz; w: 0 once the ride is too dark for the building to hide the lift or its people */
  vec4 wall;   /* place in the picture of heights = pixel * xy + zw */
  ivec4 slots; /* first tile of the wrapping window, selected actor's id, 1 while the lift moves */
  vec4 cam;    /* centre in screen metres, pixels a metre, light left by the lift's dark */
  vec4 foot;   /* where the agent stands, how fast their light falls off, strength of the building's ink */
  vec4 tone;   /* brightness, contact flash, shot flash, pressure */
  vec4 shove;  /* time left of a hit, white of the blast, the side it came from */
  vec4 tap, ring, extra; /* selection strength, clock, floor size */
  vec4 plain;  /* 1 without a hit or a ride; a contact's flash, as part of the green one */
} f;
/* The picture is the whole glass. The reference's own, with its middle and its vignette, is the part below the status icons. */
const vec2 SCREEN = vec2(720, VG_H), BELOW = vec2(720, VG_H - VG_SAFE_TOP), MIDDLE = vec2(360, VG_SAFE_TOP + BELOW.y * .5);
const float SQ = .70710678, EL = .6, EV = .8;
const vec3 INK = vec3(12, 9, 20) / 255.;
vec4 at_pixel(vec2 p, float z) { return vec4(p / SCREEN * 2. - 1., z, 1); }
/* The last pass of the reference: vignette, flashes and hits. Smooth enough to compute at corners. */
void grade_at(vec2 p, out vec3 mul, out vec3 add) {
  p = (p - vec2(0, VG_SAFE_TOP)) / BELOW * 2. - 1.;
  float rr = dot(p, p);
  float fade = f.tone.x * (1. - rr * .134) * (1. - f.tone.y * min(.5, .37 * rr)) * (1. + .117 * f.tone.z - .135 * f.tone.w * rr);
  float tint = f.shove.x * rr * rr * .44 + max(0., f.tone.w * .278 + dot(p, f.shove.zw)) * rr + f.shove.y;
  mul = (1. + f.tone.y * vec3(.37, .17, .13)) * fade;
  add = (tint * vec3(149, -24, -22) + vec3(4. * f.tone.y, 0, 0)) / 255. * fade;
}
vec2 ground(vec2 p) { /* the floor point under a pixel */
  vec2 s = f.cam.xy + (p - MIDDLE) / f.cam.z;
  float a = s.y / EL;
  return vec2(a + s.x, a - s.x) * SQ;
}
vec2 onto(vec3 p) { return MIDDLE + (vec2(SQ * (p.x - p.z), SQ * EL * (p.x + p.z) - EV * p.y) - f.cam.xy) * f.cam.z; }
vec3 rgb(uint c) { return vec3(c >> 16 & 255u, c >> 8 & 255u, c & 255u) / 255.; }
