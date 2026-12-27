#version 450
/* A block of torch light: one corner of a rectangle that lies within one tile. */
#include "frame.glsl"
#define VERTEX
#include "torch.glsl"
struct Beam { vec4 along, across, cone, light; }; /* along and across: at pixel 0, for each pixel right and down, a metre up; cone; colour and alarm */
layout(std430, binding = 7) readonly buffer Beams { Beam beam[TORCHES]; };
layout(std430, binding = 15) readonly buffer Cells { uint cell[]; };
void main() {
  const int words[5] = int[5](FOG_WORDS, FLAT_WORDS, LIT_WORDS, MIXED_WORDS, NEAR_WORDS), first[5] = int[5](0, FLAT_AT, LIT_AT, MIXED_AT, NEAR_AT);
  int at = first[KIND] + (gl_VertexIndex >> 2) * words[KIND], side = gl_VertexIndex & 1, end = gl_VertexIndex >> 1 & 1;
  vec2 p = vec2(cell[at + side] & 0xffffu, cell[at + end] >> 16) / 32.;
  int head = int(cell[at + 2]), slot = head & 255;
  Beam b = beam[head >> 8 & 15];
  /* The place in the slot's tile. The window wraps, as in tiles.vert. */
  vec2 t = p * f.map.x + f.map.yz - vec2(f.slots.xy + ivec2(slot % SLOTS_U, slot / SLOTS_U)) * vec2(TILE_U, TILE_V);
  t -= vec2(greaterThan(t, vec2(TILE_U, TILE_V) + 2.)) * vec2(SLOTS_U * TILE_U, SLOTS_V * TILE_V);
  uv = (t + 1. + vec2(0, TEX_V * slot)) / vec2(TEX_U, TEX_V * SLOTS_U * SLOTS_V);
  vec3 mul, add;
  grade_at(p, mul, add);
  mul *= f.cam.w;
  tint = vec4(b.light.rgb * mul, mul.g);
  grain_at = vec3(p / SCREEN, add.g * (-255. / 24.));
  mist_light = vec2(unpackUnorm2x16(cell[at + 3 + end])[side], KIND == FLAT ? unpackUnorm2x16(cell[at + 5 + end])[side] : 0.);
  what = ivec4(head >> 8 & 15, head >> 16 & 15, head >> 12 & 15, 0);
  if (KIND == MIXED) {
    uint slices = cell[at + 5];
    for (int i = 0; i < 4; i++) {
      terms[i] = unpackUnorm2x16(cell[at + 6 + i * 2 + end])[side];
      level[i] = FIRST + SLICE * float(slices >> (8 * i) & 255u);
    }
  } else if (KIND == NEAR) what.w = int(cell[at + 5]);
  vec2 q = p - .5; /* the reference measures at a pixel's corner */
  along = vec4(b.along.x + dot(b.along.yz, q), b.across.x + dot(b.across.yz, q), p * f.wall.xy + f.wall.zw);
  cone = b.cone;
  if (KIND == LIT && what.z == 0) cone.w = -9.; /* no light on the surface */
  rise = vec3(b.along.w, b.across.w, b.light.a);
  gl_Position = at_pixel(p, 0);
}
