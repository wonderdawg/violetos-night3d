#version 450
/* The building: a grid of quads for each tile of the window. */
#include "frame.glsl"
layout(constant_id = 0) const int STATE = CALM;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec2 light;
layout(location = 2) out vec2 grain_at;
layout(location = 3) out vec3 mul;
layout(location = 4) out vec3 add;
void main() {
  int cell = gl_VertexIndex >> 2, n = cell / (GRID * GRID);
  ivec2 slot = ivec2(n % SLOTS_U, n / SLOTS_U), tile = f.slots.xy + slot;
  vec2 corner = vec2(ivec2(cell % GRID, cell / GRID % GRID) + ivec2(gl_VertexIndex & 1, gl_VertexIndex >> 1 & 1)) / GRID;
  vec2 size = vec2(TILE_U, TILE_V), low = f.map.yz;
  /* The window wraps: take the copy of this slot that is on screen. */
  if ((vec2(tile + 1) * size).x <= low.x) tile.x += SLOTS_U;
  if ((vec2(tile + 1) * size).y <= low.y) tile.y += SLOTS_V;
  vec2 p = ((vec2(tile) + corner) * size - low) / f.map.x;
  uv = (corner * size + 1. + vec2(0, TEX_V * n)) / vec2(TEX_U, TEX_V * SLOTS_U * SLOTS_V);
  vec2 near = (p - .5 - f.foot.xy) * f.foot.z * vec2(1, 1.18743);
  light = vec2(1, .33197 / (1. + dot(near, near)) - .34229);
  grade_at(p, mul, add);
  if (STATE == CALM) light *= mul.g;
  grain_at = p / SCREEN;
  gl_Position = at_pixel(p, 0);
}
