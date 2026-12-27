/* Torch light, prepared block by block.
 *
 * Each torch lights what stands in its cone, and nine level slices of mist in it. Walls cut both short: 113 rays tell how far. Worked out
 * at every pixel that is the dearest thing in the game. But the building is known here in blocks of 18 by 16 texels, with the lowest and highest
 * surface in each, and nearly all of a beam is even: every surface there hides the same slices, and no shadow's edge crosses them. So a block becomes
 *   FOG    mist alone, interpolated between its corners
 *   FLAT   the same with light on a level surface
 *   LIT    the same with light on an uneven surface, or ink lines
 *   MIXED  up to four parts of the mist, and shadows on the surface, are decided at each pixel
 *   NEAR   any number of slices are worked out there, as around the lamp, where mist changes too fast to interpolate
 * A block whose mist or light bends too much is cut in four first. Where torches overlap, all of a block's go into one kind, so they
 * blend in the reference's order. */
#include "regions.h"
#include <math.h>
#include <stddef.h>
#include <string.h>
static const float SQ = .70710678f, EL = .6f, EV = .8f;
/* Eight points of a block: its corners, and the middles of its top, left, right and bottom sides. */
typedef float Eight __attribute__((ext_vector_type(8)));
#define LOW(a) __builtin_reduce_min(a)
#define HIGH(a) __builtin_reduce_max(a)
#define LEAST(a, b) __builtin_elementwise_min(a, b)
#define MOST(a, b) __builtin_elementwise_max(a, b)
static Eight sat(Eight a) { return LEAST(MOST(a, (Eight)0), (Eight)1); }
static Eight sm(Eight a) { a = sat(a); return a * a * (3 - 2 * a); }
static float least(float a, float b) { return a < b ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }

/* ---- How far each ray reaches ---- */
enum { LEVELS = 7 }; /* shortest and longest ray of every run of 1, 2, 4 ... 64 */
typedef struct { float shortest[LEVELS][RAYS + 1], longest[LEVELS][RAYS + 1]; } Rays;
static void cast(const View *v, const VBeam *b, Rays *out) { /* cast() of the reference, for all rays at once */
  float far = b->light.range, slope = b->light.spread, ux[RAYS + 1], uz[RAYS + 1], ix[RAYS + 1], iz[RAYS + 1], *length = out->shortest[0];
  float side = far * slope, l = b->x, t = b->z, r = l, d = t;
  for (int k = -1; k <= 1; k += 2) {
    float x = b->x + b->dx * far - b->dz * side * k, z = b->z + b->dz * far + b->dx * side * k;
    l = least(l, x); r = most(r, x); t = least(t, z); d = most(d, z);
  }
  for (int i = 0; i <= RAYS; i++) {
    float s = slope * (2.f * i / RAYS - 1);
    ux[i] = b->dx - b->dz * s; uz[i] = b->dz + b->dx * s;
    ix[i] = fabsf(ux[i]) < 1e-6f ? 1e8f : 1 / ux[i]; iz[i] = fabsf(uz[i]) < 1e-6f ? 1e8f : 1 / uz[i];
    length[i] = far;
  }
  for (int n = 0; n < v->leaves; n++) {
    VLeaf leaf = v->leaf[n];
    if (leaf.open > .8f || leaf.x < l - 1 || leaf.x > r + 1 || leaf.z < t - 1 || leaf.z > d + 1) continue;
    float gap = -.9f + 1.8f * leaf.open * leaf.open * (3 - 2 * leaf.open);
    for (int i = 0; i <= RAYS; i++) {
      float over = leaf.side ? ux[i] : uz[i], at = (leaf.side ? leaf.x - b->x : leaf.z - b->z) / over;
      float along = leaf.side ? b->z + uz[i] * at - leaf.z : b->x + ux[i] * at - leaf.x;
      if (fabsf(over) >= 1e-4f && at > 0 && at < length[i] && along > gap && along < .96f) length[i] = at;
    }
  }
  for (int n = 0; n < v->solids; n++) {
    VSolid s = v->solid[n];
    if (s.r < l || s.l > r || s.b < t || s.t > d) continue;
    float a = s.l - b->x, c = s.r - b->x, e = s.t - b->z, g = s.b - b->z;
    for (int i = 0; i <= RAYS; i++) {
      float x1 = a * ix[i], x2 = c * ix[i], z1 = e * iz[i], z2 = g * iz[i];
      float in = most(least(x1, x2), least(z1, z2)), go = least(most(x1, x2), most(z1, z2)), hit = in <= go && go >= 0 ? most(in, 0) : 1e9f;
      length[i] = least(length[i], hit);
    }
  }
  memcpy(out->longest[0], length, sizeof out->longest[0]);
  for (int n = 1; n < LEVELS; n++) for (int i = 0, half = 1 << (n - 1); i + 2 * half <= RAYS + 1; i++) {
    out->shortest[n][i] = least(out->shortest[n - 1][i], out->shortest[n - 1][i + half]);
    out->longest[n][i] = most(out->longest[n - 1][i], out->longest[n - 1][i + half]);
  }
}
static void reach(const Rays *r, float q0, float q1, float *shortest, float *longest) { /* of the rays between two places across the beam */
  int a = (int)most(0, least(RAYS, RAYS * .5f * (q0 + 1) - .01f)), b = (int)most(0, least(RAYS, RAYS * .5f * (q1 + 1) + .01f)), n = 31 - __builtin_clz((unsigned)(b - a + 1));
  *shortest = least(r->shortest[n][a], r->shortest[n][b + 1 - (1 << n)]);
  *longest = most(r->longest[n][a], r->longest[n][b + 1 - (1 << n)]);
}

/* ---- Blocks ---- */
enum { DARK = 0, BRIGHT = 1, SHADED = 3 }; /* a surface: its light needs working out; it also needs the rays */
typedef struct {
  float x0, y0, x1, y1;       /* pixels */
  uint8_t slot, torch, kind, surface;
  uint16_t block, slices;     /* slices: those that not every pixel sees whole, worked out by a near block */
  int rays, terms;            /* of the terms, how many need a ray: they come first */
  uint8_t term[SLICES];       /* a slice */
  float mist[4], light[4], part[SLICES][4];
} Cell;
enum { MOST_CELLS = 12288, CROWDED = 7168 /* from here on no block is cut twice */, BLOCKS = SLOTS_U * SLOTS_V * BLOCKS_U * BLOCKS_V / 4 };
static Cell made[MOST_CELLS];
static int cells;
static struct { Vec4 along, across; float height, climb, spread, far; Rays rays; } now; /* the torch at hand */
static const Ground *ground;
static int tinted; /* a hit colours the picture: only blocks that light surfaces follow it */

/* How far the straight lines between corners miss a value in the middle of a block and of its sides. */
static float bend(Eight a) {
  Eight side = __builtin_elementwise_abs(a - (a.s00000012 + a.s33331233) * .5f); /* the last four: each side's middle against its ends */
  float middle = (a.s4 + a.s5 + a.s6 + a.s7) * .5f - (a.s0 + a.s1 + a.s2 + a.s3) * .25f; /* right for anything up to a square */
  return most(fabsf(middle - (a.s0 + a.s3) * .5f), HIGH(side.hi));
}
static Eight thickness(Eight d, Eight q, float up) { /* of a slice, along the beam and across it; as in torch.frag */
  Eight e = MOST(d, (Eight)0), rest = (up - now.height - e * now.climb) / (.16f + e * .271f);
  return MOST(1 - rest * rest - q * q, (Eight)0) * sat((now.far - e) * 1.4f) * (1.183f - e * .15f + 1.14f / (1 + e * 4.7f)) * (.157f / (float)MOST_MIST);
}
static Eight bounce(Eight along, Eight across, float y) { /* light on a surface in full view of the lamp */
  Eight x = along + now.along.w * y, z = across + now.across.w * y, q = z / MOST(now.spread * x + .055f, (Eight).02f);
  return sm((1 - __builtin_elementwise_abs(q)) * 6.5f) * sm((now.far + .025f - x) * 1.58f) * (.93f - .45f * q * q) * sat((x - .12f) * .49f + y * .71f) * least(1, most(0, (2.6f - y) * 1.34f)) / (float)MOST_MIST;
}
/* Whether the surfaces between two heights are dark, lit or shaded, and even enough to interpolate. */
static int surface(Eight along, Eight across, float y0, float y1, Cell *c, int *bent) {
  y0 = most(y0, -.1f); y1 = least(y1, 2.6f);
  if (y1 < y0) return DARK;
  Eight xa = along + now.along.w * y0, xb = along + now.along.w * y1, za = across + now.across.w * y0, zb = across + now.across.w * y1;
  float x0 = least(LOW(xa), LOW(xb)), x1 = most(HIGH(xa), HIGH(xb));
  if (x1 <= .017f || x0 >= now.far + .14f) return DARK;
  Eight qa = za / MOST(now.spread * xa + .055f, (Eight).02f), qb = zb / MOST(now.spread * xb + .055f, (Eight).02f);
  float q0 = least(LOW(qa), LOW(qb)), q1 = most(HIGH(qa), HIGH(qb)), shortest, longest;
  if (x0 > -.05f && (q0 >= 1 || q1 <= -1)) return DARK;
  if (x0 < 0) { *bent = 1; return SHADED; }
  reach(&now.rays, q0, q1, &shortest, &longest);
  if (x0 >= least(now.far, longest + (y1 > .21f ? .12f : 0)) + .14f) return DARK;
  if (x1 >= least(now.far, shortest + (y0 > .21f ? .12f : 0)) + .14f) {
    if (shortest < now.far - .001f) return SHADED;
  }
  if (y1 > .24f && shortest < now.far - .1f && x1 > shortest - .37f) return SHADED;
  Eight a = bounce(along, across, y0), b = bounce(along, across, y1), mean = (a + b) * .5f;
  if (HIGH(__builtin_elementwise_abs(a - b)) > .006f) return BRIGHT;
  if (bend(mean) > .0025f || x1 >= now.far + .14f) { *bent = 1; return BRIGHT; }
  for (int i = 0; i < 4; i++) c->light[i] = mean[i];
  return BRIGHT | 4; /* even */
}
/* One block, or a quarter of one, or a quarter of that. Returns 0 if it bends too much for its size. */
static int cell(Cell *c, int low, int high, int hides, int line, int last) {
  const float middle = (c->x0 + c->x1) * .5f - .5f, half = (c->y0 + c->y1) * .5f - .5f, l = c->x0 - .5f, r = c->x1 - .5f, t = c->y0 - .5f, b = c->y1 - .5f;
  const Eight x = {l, r, l, r, middle, l, r, middle}, y = {t, t, b, b, t, half, half, b};
  const float limit = last ? .012f : .0025f;
  Eight along = now.along.x + x * now.along.y + y * now.along.z, across = now.across.x + x * now.across.y + y * now.across.z, even = 0;
  Eight group[SLICES + 1], ray[SLICES];
  uint8_t of_ray[SLICES];
  int most_hidden = 31 - __builtin_clz((unsigned)hides), groups = 0, bent = 0, rays = 0, near = 0, smooth = 0;
  c->slices = 0;
  memset(c->light, 0, sizeof c->light);
  int lit = surface(along, across, low / 2048.f - 4, high / 2048.f - 4, c, &bent);
  if (!last && (bent || lit == SHADED)) return 0; /* a whole block is given up as soon as it can be */
  const float a0 = (along.s0 + along.s3) * .5f, c0 = (across.s0 + across.s3) * .5f, span = fabsf(now.along.y) * (r - middle) + fabsf(now.along.z) * (b - half), wing = fabsf(now.across.y) * (r - middle) + fabsf(now.across.z) * (b - half);
  for (int i = __builtin_ctz((unsigned)hides); i < SLICES; i++) {
    float up = (float)FIRST + (float)SLICE * i, d0 = a0 + now.along.w * up - span, d1 = d0 + 2 * span, s0 = c0 + now.across.w * up - wing, s1 = s0 + 2 * wing, wide = now.spread * d1 + .081f, shortest, longest;
    if (d1 < 0 || d0 > now.far || s0 > wide || s1 < -wide || fabsf(up - now.height) - d1 * fabsf(now.climb) > .16f + d1 * .271f) continue;
    Eight d = along + now.along.w * up, s = across + now.across.w * up, q = s / MOST(now.spread * d + .081f, (Eight).02f);
    float q0 = LOW(q), q1 = HIGH(q);
    if (d0 > -.05f && (q0 >= 1 || q1 <= -1)) continue;
    reach(&now.rays, q0, q1, &shortest, &longest);
    if (d0 > longest) continue;
    Eight m = thickness(d, q, up);
    if (d0 > .3f && HIGH(m) <= 0) continue;
    if (d0 < 0 || bend(m) > limit) { if (!last) return 0; c->slices |= 1 << i; near = 1; continue; }
    if (d1 > shortest && shortest < now.far - .001f) { if (!last) return 0; c->slices |= 1 << i; ray[rays] = m; of_ray[rays++] = (uint8_t)i; continue; }
    if (i >= most_hidden) {
      smooth |= 1 << i;
      even += m;
      continue;
    }
    /* No surface here lies between the slices of one group: the same pixels see them. */
    int own = 31 - __builtin_clz((unsigned)hides & ((2u << i) - 1));
    if (!groups || c->term[groups - 1] != own) { group[groups] = 0; c->term[groups++] = (uint8_t)own; }
    group[groups - 1] += m;
    c->slices |= 1 << i;
  }
  if (!c->slices && !lit && HIGH(even) <= 0) { c->kind = 255; return 1; }
  /* Where mist takes one of its two steps of tone, the edge must stay smooth. */
  Eight all = even;
  for (int g = 0; g < groups; g++) all += group[g];
  for (int n = 0; n < rays; n++) all += ray[n];
  float thin = LOW(even) * (float)MOST_MIST, thick = HIGH(all) * (float)MOST_MIST;
  int steep = (thin < .09f && thick > .035f) || (thin < .475f && thick > .425f);
  if (!last && (bend(even) > (steep ? .0006f : limit))) return 0;
  if (last == 1 && steep && !near && most(bend(even), bend(all)) > .0025f && cells < CROWDED) return 0; /* smaller pieces cost no more a pixel */
  if (steep && bend(even) > .005f) { near = 1; c->slices |= smooth; even = 0; }
  near |= rays + groups > 4;
  if (!last && near) return 0;
  if (near) rays = groups = 0;
  for (int g = groups; g--;) { c->term[rays + g] = c->term[g]; for (int k = 0; k < 4; k++) c->part[rays + g][k] = group[g][k]; }
  for (int n = 0; n < rays; n++) { c->term[n] = of_ray[n]; for (int k = 0; k < 4; k++) c->part[n][k] = ray[n][k]; }
  for (int k = 0; k < 4; k++) c->mist[k] = even[k];
  c->rays = rays; c->terms = rays + groups;
  c->surface = (uint8_t)(lit & 3);
  c->kind = near ? NEAR : c->terms || lit == SHADED ? MIXED : (lit && !(lit & 4)) || line ? LIT : lit || tinted ? FLAT : FOG;
  return 1;
}
static float edge(int texel, float from) { return ((float)texel - from) / ground->step; } /* its pixel: the same from both sides, or a line of pixels falls between two tiles */
static void add(const VBeam *b, int torch, int slot, int bu, int bv, int left, int top) { /* a block of 2 x 2 small ones; left, top: the tile's first texel */
  const Blocks *tile = &ground->blocks[slot / SLOTS_U][slot % SLOTS_U];
  for (int whole = 1, n = 0; n < 4; whole = 0) {
    int i = 2 * bu + (n & 1), j = 2 * bv + (n >> 1), low = 65535, high = 0, line = 0, hides = 0;
    if (whole) { i = 2 * bu; j = 2 * bv; }
    for (int y = j; y <= j + whole; y++) for (int x = i; x <= i + whole; x++) {
      low = tile->low[y][x] < low ? tile->low[y][x] : low; high = tile->high[y][x] > high ? tile->high[y][x] : high; line |= tile->line[y][x]; hides |= tile->hides[y][x];
    }
    Cell *c = &made[cells];
    c->x0 = most(b->l, edge(left + i * 9, ground->left)); c->x1 = least(b->r, edge(left + (i + 1 + whole) * 9, ground->left));
    c->y0 = most(b->t, edge(top + BLOCK_V(j), ground->top)); c->y1 = least(b->b, edge(top + BLOCK_V(j + 1 + whole), ground->top));
    c->slot = (uint8_t)slot; c->torch = (uint8_t)torch; c->block = (uint16_t)(slot * (BLOCKS_U * BLOCKS_V / 4) + bv * (BLOCKS_U / 2) + bu);
    int done = c->x0 >= c->x1 || c->y0 >= c->y1 ? 2 : cell(c, low, high, hides, line, !whole);
    if (done == 1 && c->kind != 255 && cells < MOST_CELLS - 1) cells++;
    if (whole) { if (done) return; continue; }
    n++;
    if (done) continue;
    /* The edge of a cloud of mist: four pieces of a small block. */
    const Cell all = *c;
    const float x = (all.x0 + all.x1) * .5f, y = (all.y0 + all.y1) * .5f;
    for (int k = 0; k < 4; k++) {
      Cell *d = &made[cells];
      *d = all;
      if (k & 1) d->x0 = x; else d->x1 = x;
      if (k & 2) d->y0 = y; else d->y1 = y;
      cell(d, low, high, hides, line, 2);
      if (d->kind != 255 && cells < MOST_CELLS - 1) cells++;
    }
  }
}
static void blocks_of(const VBeam *b, int torch) {
  const float step = ground->step, tu = step / TILE_U, tv = step / TILE_V;
  int u0 = (int)floorf(b->l * tu + ground->left / TILE_U), u1 = (int)floorf(b->r * tu + ground->left / TILE_U), v0 = (int)floorf(b->t * tv + ground->top / TILE_V), v1 = (int)floorf(b->b * tv + ground->top / TILE_V);
  for (int v = v0; v <= v1; v++) for (int u = u0; u <= u1; u++) {
    float left = (u * TILE_U - ground->left) / step, top = (v * TILE_V - ground->top) / step;
    int slot = (v % SLOTS_V + SLOTS_V) % SLOTS_V * SLOTS_U + (u % SLOTS_U + SLOTS_U) % SLOTS_U;
    for (int j = 0; j < BLOCKS_V / 2; j++) for (int i = 0; i < BLOCKS_U / 2; i++) {
      float x = left + (i * 18 + 9) / step - .5f, y = top + (float)(BLOCK_V(2 * j) + 8) / step - .5f;
      float along = now.along.x + x * now.along.y + y * now.along.z, across = now.across.x + x * now.across.y + y * now.across.z;
      /* Skip what no height up to 2.6 m brings into the cone. A block is within .3 m of its middle. */
      float a1 = along + now.along.w * 2.6f, c1 = across + now.across.w * 2.6f, a0 = most(along, a1), reach = least(now.far + .14f, a0 + .3f) * now.spread + .4f;
      if (a0 < -.4f || least(along, a1) > now.far + .5f || least(across, c1) > reach || most(across, c1) < -reach) continue;
      add(b, torch, slot, i, j, u * TILE_U, v * TILE_V);
    }
  }
}

/* ---- To the GPU ---- */
static uint32_t pair(float a, float b, float scale) { return (uint32_t)(least(1, most(0, a)) * scale + .5f) | (uint32_t)(least(1, most(0, b)) * scale + .5f) << 16; }
static uint32_t *corners(uint32_t *w, const float m[4]) { *w++ = pair(m[0], m[1], 65535); *w++ = pair(m[2], m[3], 65535); return w; }
static void emit(void) {
  static const int words[5] = {FOG_WORDS, FLAT_WORDS, LIT_WORDS, MIXED_WORDS, NEAR_WORDS}, first[6] = {0, FLAT_AT, LIT_AT, MIXED_AT, NEAR_AT, CELL_WORDS};
  static struct { uint8_t torches, kind; int torch; VRect all; } on[BLOCKS];
  static const float none[4];
  int count[5] = {0}, crossed = 0;
  memset(on, 0, sizeof on);
  for (int i = 0; i < cells; i++) {
    const Cell *c = &made[i];
    if (on[c->block].torch != c->torch + 1) { on[c->block].torches++; on[c->block].torch = c->torch + 1; }
    if (c->kind > on[c->block].kind) on[c->block].kind = c->kind;
    VRect *r = &on[c->block].all, own = {(int16_t)floorf(c->x0), (int16_t)floorf(c->y0), (int16_t)ceilf(c->x1), (int16_t)ceilf(c->y1), 1};
    *r = r->color ? (VRect){(int16_t)least(r->x0, own.x0), (int16_t)least(r->y0, own.y0), (int16_t)most(r->x1, own.x1), (int16_t)most(r->y1, own.y1), 1} : own;
  }
  uint32_t *out = vg_region(R_CELLS);
  VRect *full = (VRect *)vg_region(R_RECTS) + CROSSED;
  for (int i = 0; i < cells; i++) {
    const Cell *c = &made[i];
    int shared = on[c->block].torches > 1, kind = shared ? on[c->block].kind : c->kind;
    if ((count[kind] + 1) * words[kind] > first[kind + 1] - first[kind]) continue;
    uint32_t *w = out + first[kind] + count[kind]++ * words[kind], a = (uint32_t)(c->x0 * 32 + .5f), b = (uint32_t)(c->x1 * 32 + .5f), t = (uint32_t)(c->y0 * 32 + .5f), e = (uint32_t)(c->y1 * 32 + .5f);
    *w++ = a | t << 16; *w++ = b | e << 16;
    *w++ = c->slot | (uint32_t)c->torch << 8 | (uint32_t)c->surface << 12 | (uint32_t)c->rays << 16;
    w = corners(w, c->mist);
    if (kind == FLAT) corners(w, c->light);
    if (kind == NEAR) *w = c->slices;
    if (kind == MIXED) {
      uint32_t slices = 0;
      for (int k = 0; k < c->terms; k++) slices |= (uint32_t)c->term[k] << (8 * k);
      *w++ = slices;
      for (int k = 0; k < 4; k++) w = corners(w, k < c->terms ? c->part[k] : none);
    }
    /* Where two torches meet, light can pass full brightness. */
    if (shared && on[c->block].all.color && crossed < MOST_CROSSED) { full[crossed++] = on[c->block].all; on[c->block].all.color = 0; }
  }
  for (int k = FOG; k <= NEAR; k++) {
    if (count[k]) vg_region_dirty(R_CELLS, (uint32_t)first[k] * 4, (uint32_t)(count[k] * words[k]) * 4);
    vg_set_draw((unsigned)(D_FOG + k), 0, (uint32_t)count[k] * 6, 0, 1);
  }
  vg_region_dirty(R_RECTS, CROSSED * sizeof *full, (uint32_t)crossed * sizeof *full);
  vg_set_draw(D_LIMIT, CROSSED * 6, (uint32_t)crossed * 6, 0, 1);
}
void torches(const Ground *g) {
  const View *v = g->v;
  const float rise = SQ * EV / EL, a = 1 / v->zoom, x0 = v->cx - VG_W * .5f * a, y0 = v->cy - MIDDLE * a; /* the ground under pixel 0, in screen metres */
  Beam *out = vg_region(R_BEAMS);
  ground = g;
  cells = 0;
  tinted = v->hit > 0 || v->punch > 0 || v->pressure > 0 || v->blast > 0;
  for (int i = 0; i < v->beams; i++) {
    const VBeam *b = &v->beam[i];
    const VLight *l = &b->light;
    float gx = SQ * (y0 / EL + x0) - b->x, gz = SQ * (y0 / EL - x0) - b->z, right = SQ * a, down = SQ * a / EL, tint = l->alarm, bright = l->gain * (122 / 255.f);
    now.along = (Vec4){gx * b->dx + gz * b->dz, right * (b->dx - b->dz), down * (b->dx + b->dz), rise * (b->dx + b->dz)};
    now.across = (Vec4){gz * b->dx - gx * b->dz, -right * (b->dx + b->dz), down * (b->dx - b->dz), rise * (b->dx - b->dz)};
    now.height = l->from.y; now.climb = l->axis.y; now.spread = l->spread; now.far = l->range;
    out[i] = (Beam){now.along, now.across, {now.height, now.climb, now.spread, now.far}, {1.25f * bright, 1.014f * bright * (1 - .75f * tint), .61f * bright * (1 - .737f * tint), tint * (62 / 122.f / 1.25f) / l->gain}};
    cast(v, b, &now.rays);
    uint16_t *ray = (uint16_t *)((uint8_t *)vg_region(R_RAYS) + (uint32_t)i * vg_region_pitch(R_RAYS));
    for (int k = 0; k <= RAYS; k++) ray[k] = (uint16_t)(now.rays.shortest[0][k] * (float)RAY_SCALE + .5f);
    blocks_of(b, i);
  }
  vg_region_dirty(R_BEAMS, 0, (uint32_t)((size_t)v->beams * sizeof *out));
  vg_region_dirty(R_RAYS, 0, (uint32_t)v->beams * vg_region_pitch(R_RAYS));
  emit();
}
static float step(float a) { a = most(0, least(1, a)); return a * a * (3 - 2 * a); }
static uint16_t half(float a) { /* 0 to 2 as a 16-bit float */
  union { float f; uint32_t u; } w = {a};
  return a < 6.2e-5f ? 0 : (uint16_t)((w.u + 0x1000 - (112u << 23)) >> 13);
}
void torches_open(void) { /* two steps of tone, for mist and for light on a surface */
  uint16_t *out = vg_region(R_CURVE);
  for (int i = 0; i < CURVE; i++) {
    float a = (i + .5f) / CURVE * (float)MOST_MIST;
    out[2 * i] = half(.246f * step((a - .039f) * 22.727f) + .31f * step((a - .431f) * 26.316f) + .451f * a);
    out[2 * i + 1] = half(.41f * a + .351f * step((a - .044f) * 18.182f) + .307f * step((a - .54f) * 25.641f));
  }
  vg_region_dirty(R_CURVE, 0, CURVE * 4);
}
