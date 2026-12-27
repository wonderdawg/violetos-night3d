/* Turns one View of the game into this frame's GPU data. */
#include "bake.h"
#include "people.h"
#include "regions.h"
#include <math.h>
#include <string.h>
int scene_everywhere;
enum { CELL = 16, CELLS_X = VG_W / CELL, ICON_ROWS = (VG_SAFE_TOP + CELL - 1) / CELL, EDGE = VG_SAFE_TOP - ICON_ROWS * CELL, CELLS_Y = (VG_H - EDGE + CELL - 1) / CELL, LAST_FLOOR = 4, A_FRAME = 6, IN_THE_DARK = 18 /* how much of the building is sent ahead, as load() counts */ };
static const float SQ = .70710678f, EL = .6f, EV = .8f;
static float least(float a, float b) { return a < b ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }
static void quads(int slot, int first, int count) { vg_set_draw((unsigned)slot, (uint32_t)first * 6, (uint32_t)count * 6, 0, 1); }

/* ---- Where things are on screen ---- */
static const View *v;
static float at_x(float x, float z) { return VG_W * .5f + (SQ * (x - z) - v->cx) * v->zoom; }
static float at_y(float x, float y, float z) { return MIDDLE + (SQ * EL * (x + z) - EV * y - v->cy) * v->zoom; }

/* A picture of which 16-pixel cells hold something, turned into few rectangles. None is wider or taller than BLOCK cells:
 * the picture's grading is computed at their corners. They are counted from the status icons: the first row begins at EDGE, above the picture. */
enum { BLOCK = 4 };
typedef struct { uint64_t row[CELLS_Y]; } Mask;
static void mark(Mask *m, float l, float t, float r, float b) {
  int x0 = (int)most(l, 0) / CELL, y0 = ((int)most(t, 0) - EDGE) / CELL, x1 = (int)least(r, VG_W - 1) / CELL, y1 = ((int)least(b, VG_H - 1) - EDGE) / CELL;
  if (r < 0 || b < 0 || x0 > x1) return;
  uint64_t bits = ((1ull << (x1 - x0 + 1)) - 1) << x0;
  for (int y = y0; y <= y1; y++) m->row[y] |= bits;
}
static int cover(const Mask *m, VRect *out) {
  static Mask full;
  int n = 0;
  if (scene_everywhere) { memset(&full, 255, sizeof full); m = &full; }
  for (int y = 0, next; y < CELLS_Y; y = next) {
    for (next = y + 1; next < CELLS_Y && next < y + BLOCK && next != ICON_ROWS && m->row[next] == m->row[y]; next++) {}
    for (uint64_t left = m->row[y] & ((1ull << CELLS_X) - 1); left;) {
      int x0 = __builtin_ctzll(left), x1 = x0 + __builtin_ctzll(~(left >> x0));
      if (x1 > x0 + BLOCK) x1 = x0 + BLOCK;
      if (n < CELLS) out[n++] = (VRect){(int16_t)(x0 * CELL), (int16_t)most(y * CELL + EDGE, 0), (int16_t)(x1 * CELL), (int16_t)least(next * CELL + EDGE, VG_H), 0};
      left &= ~(((1ull << (x1 - x0)) - 1) << x0);
    }
  }
  return n;
}

/* ---- The building: tiles wrap around a window that follows the camera ---- */
static struct { int level, u, v; } slot_has[SLOTS_V][SLOTS_U];
static Blocks blocks[SLOTS_V][SLOTS_U];
static uint8_t arrived[SLOTS_V]; /* slots filled in this frame, a bit each */
static int under(int a, int n) { return (a % n + n) % n; }
/* Returns what it sends, in 64 KB: a tile is one, and the first of a row of slots two more, as heights are sent by the row. */
static int load(int level, int tu, int tv, int wait) {
  int x = under(tu, SLOTS_U), y = under(tv, SLOTS_V);
  if (slot_has[y][x].level == level + 1 && slot_has[y][x].u == tu && slot_has[y][x].v == tv) return 0;
  static Tile t;
  if (!bake_copy(level, tu, tv, wait, &t)) return 0;
  const struct { int region; const void *from; uint32_t row; } part[] = {{R_NIGHT, t.night, sizeof *t.night}, {R_PAINT, t.paint, sizeof *t.paint}};
  for (int i = 0; i < 2; i++) {
    uint32_t pitch = vg_region_pitch(part[i].region), at = (uint32_t)(y * SLOTS_U + x) * TEX_V * pitch;
    for (uint32_t k = 0; k < TEX_V; k++) memcpy((uint8_t *)vg_region(part[i].region) + at + k * pitch, (const uint8_t *)part[i].from + k * part[i].row, part[i].row);
  }
  /* Heights are never filtered, so they are kept without borders: one picture that wraps as the window does. */
  uint32_t pitch = vg_region_pitch(R_HEIGHTS), at = (uint32_t)(y * TILE_V) * pitch;
  for (int k = 0; k < TILE_V; k++) memcpy((uint8_t *)vg_region(R_HEIGHTS) + at + (uint32_t)k * pitch + x * TILE_U * 2, &t.height[k + 1][1], TILE_U * 2);
  int cost = arrived[y] ? 1 : 3;
  arrived[y] |= (uint8_t)(1 << x);
  blocks[y][x] = t.blocks;
  slot_has[y][x].level = level + 1; slot_has[y][x].u = tu; slot_has[y][x].v = tv;
  return cost;
}
/* Reports the filled slots. The kit keeps 64 spans of a frame and past that sends everything between the first and the last, so when a whole
 * screen is new, small gaps are sent too. */
static void report(void) {
  enum { MOST_RUNS = 22 };
  struct { int from, to; } run[SLOTS_U * SLOTS_V / 2 + 1];
  int runs = 0;
  for (int i = 0; i < SLOTS_U * SLOTS_V; i++) if (arrived[i / SLOTS_U] >> (i % SLOTS_U) & 1) {
    if (!runs || i > run[runs - 1].to) run[runs++].from = i;
    run[runs - 1].to = i + 1;
  }
  for (int at; runs > MOST_RUNS; runs--) { /* close the smallest gap */
    at = 1;
    for (int i = 2; i < runs; i++) if (run[i].from - run[i - 1].to < run[at].from - run[at - 1].to) at = i;
    run[at - 1].to = run[at].to;
    memmove(run + at, run + at + 1, (size_t)(runs - at - 1) * sizeof *run);
  }
  for (int region = R_NIGHT; region <= R_PAINT; region++) {
    uint32_t slot = TEX_V * vg_region_pitch((unsigned)region);
    for (int i = 0; i < runs; i++) vg_region_dirty((unsigned)region, (uint32_t)run[i].from * slot, (uint32_t)(run[i].to - run[i].from) * slot);
  }
  uint32_t row = TILE_V * vg_region_pitch(R_HEIGHTS);
  for (uint32_t y = 0; y < SLOTS_V; y++) if (arrived[y]) vg_region_dirty(R_HEIGHTS, y * row, row);
  memset(arrived, 0, sizeof arrived);
}
static void building(Frame *f) {
  const float step = (float)TEXELS / v->zoom;
  int dark = v->drop >= .999f, level = v->level;
  /* The lift's dark is the time to change floors: the camera already stands where it will arrive. */
  if (dark && v->mode == RIDING && !v->arriving) level++;
  float origin[2], there[2], x = v->landing_x;
  bake_origin(level, origin);
  float left = origin[0] + v->cx * (float)TEXELS - VG_W * step * .5f, top = origin[1] + v->cy * (float)TEXELS - MIDDLE * step;
  float middle_u = left + VG_W * step * .5f, middle_v = top + VG_H * step * .5f;
  /* To have ready: where the lift arrives, or where a new game starts, on the last floor, behind the pause menu and after a loss. */
  int again = level == LAST_FLOOR || v->mode == PAUSED || v->mode == LOST, next = again ? 0 : level + 1;
  float next_x = again ? 4.1f : SQ * (x - 1.36f), next_y = again ? 13.2f : SQ * EL * (x + 1.36f) - EV * .74f;
  bake_origin(next, there);
  const float next_u = there[0] + next_x * (float)TEXELS, next_v = there[1] + next_y * (float)TEXELS + (VG_H * .5f - MIDDLE) * step; /* the middle of that picture */
  /* Tiles are baked where the camera will be in a third of a second. */
  static float was_u, was_v;
  float ahead_u = (middle_u - was_u) * 20, ahead_v = (middle_v - was_v) * 20;
  if (fabsf(ahead_u) > 1500 || fabsf(ahead_v) > 1500) ahead_u = ahead_v = 0; /* it jumped */
  was_u = middle_u; was_v = middle_v;
  static float start_u, start_v; /* the first view of this floor */
  static int start_level = -1;
  if (level != start_level) { start_level = level; start_u = middle_u; start_v = middle_v; }
  bake_aim(level, middle_u + most(-190, least(190, ahead_u)), middle_v + most(-320, least(320, ahead_v)), next, next_u, next_v);
  left += .5f - .5f * step; top += .5f - .5f * step;
  f->map = (Vec4){step, left, top, v->drop > .18f ? 0 : 1};
  int u0 = (int)floorf(left / TILE_U), u1 = (int)floorf((left + VG_W * step) / TILE_U), v0 = (int)floorf(top / TILE_V), v1 = (int)floorf((top + VG_H * step) / TILE_V);
  f->slots[0] = (int)floorf((float)u0 / SLOTS_U) * SLOTS_U;
  f->slots[1] = (int)floorf((float)v0 / SLOTS_V) * SLOTS_V;
  f->wall = (Vec4){step / (SLOTS_U * TILE_U), step / (SLOTS_V * TILE_V), left / (SLOTS_U * TILE_U) - (float)(f->slots[0] / SLOTS_U), top / (SLOTS_V * TILE_V) - (float)(f->slots[1] / SLOTS_V)};
  int n = 0;
  for (int tv = v0; tv <= v1; tv++) for (int tu = u0; tu <= u1; tu++) if (!dark) load(level, tu, tv, 1); else if (n < IN_THE_DARK) n += load(level, tu, tv, 0);
  int first_u = (int)floorf(middle_u / TILE_U - SLOTS_U * .5f + .5f), first_v = (int)floorf(middle_v / TILE_V - SLOTS_V * .5f + .5f);
  if (v->mode == PAUSED || v->mode == LOST || v->mode == WON) {
    /* A new game may follow, or after a loss this floor again. The slots out of sight can hold a part of its first picture. */
    int to = v->mode == LOST ? level : next;
    float nu = (to == level ? start_u : next_u) - VG_W * step * .5f, nv = (to == level ? start_v : next_v) - VG_H * step * .5f;
    for (int tv = (int)floorf(nv / TILE_V); tv * TILE_V < nv + VG_H * step; tv++) for (int tu = (int)floorf(nu / TILE_U); tu * TILE_U < nu + VG_W * step; tu++)
      if (n < A_FRAME && (under(tu - u0, SLOTS_U) > u1 - u0 || under(tv - v0, SLOTS_V) > v1 - v0)) n += load(to, tu, tv, 0);
    report();
    return;
  }
  /* The rest of the window a little at a time; at first at once, for the first picture sends everything anyway. */
  static int opened;
  for (int i = 0; i < SLOTS_U * SLOTS_V && (!opened || n < (dark ? IN_THE_DARK : A_FRAME)); i++) n += load(level, first_u + i % SLOTS_U, first_v + i / SLOTS_U, !opened);
  if (!opened) bake_opened();
  opened = 1;
  report();
}

/* ---- People ---- */
static Vec4 wide(Vec3 a, float w) { return (Vec4){a.x, a.y, a.z, w}; }
static float square(float x, float z) { return x * x + z * z; }
/* No part of a limb is further than .37 m from its joint. */
static VRect limb(const VActor *a, int i) {
  Vec3 p = a->bone[i].p;
  float x = at_x(p.x, p.z), y = at_y(p.x, p.y, p.z), r = .37f * v->zoom;
  return (VRect){(int16_t)most(-999, least(x - r, 9999)), (int16_t)most(-999, least(y - r, 9999)), (int16_t)most(-999, least(x + r + 1, 9999)), (int16_t)most(-999, least(y + r + 1, 9999)), 0};
}
static int on_screen(const VActor *a) {
  for (int i = 0; i <= TOOL; i++) { VRect r = limb(a, i); if (r.x1 > 0 && r.y1 > 0 && r.x0 < VG_W && r.y0 < VG_H) return 1; }
  return 0;
}
static void person(Person *p, const VActor *a, Mask *cells) {
  for (int i = 0; i < BONES; i++) {
    const Bone *b = &a->bone[i];
    p->bone[i][0] = wide(b->p, 1); p->bone[i][1] = wide(b->x, 0); p->bone[i][2] = wide(b->y, 0); p->bone[i][3] = wide(b->z, 0);
    if (i > TOOL) continue;
    VRect r = limb(a, i);
    mark(cells, r.x0, r.y0, r.x1, r.y1);
  }
  memcpy(p->pigment, a->pigment, sizeof a->pigment);
  memcpy(p->pigment + 10, a->lit, sizeof a->lit);
  p->bounce = wide(a->bounce, 0); p->lamp = wide(a->lamp, 0); p->light = (Vec4){a->under, a->lantern, a->key, a->red};
  memset(p->near, 0, sizeof p->near);
  for (int i = 0; i < a->near_count; i++) p->near[i >> 3] |= (uint32_t)a->near[i] << (4 * (i & 7));
  /* Doors between them and the eye. */
  int boxes = 0;
  if (v->mode != RIDING) for (int i = 0; i < v->boxes && boxes < 4; i++) {
    float dx = v->box[i].x - a->at.x, dz = v->box[i].z - a->at.z, toward = (dx + dz) * SQ;
    if (toward > -2 && toward < 4.2f && fabsf(dx - dz) * SQ < 1.7f + fabsf(v->box[i].ax) + fabsf(v->box[i].az)) p->near[2] |= (uint32_t)i << (8 * boxes++);
  }
  p->who[0] = a->who + 1; p->who[1] = a->cutaway; p->who[2] = a->near_count; p->who[3] = boxes;
}
static void people(Mask *cells) {
  People *g = vg_region(R_ACTORS);
  const float rise = SQ * EV / EL;
  int n = 0, guards;
  for (int i = 0; i < MAX_ACTORS; i++) {
    const VLight *l = &v->light[i];
    g->light[i] = (Light){wide(l->from, l->gain), wide(l->axis, l->alarm), {l->spread, l->range, 0, 0}};
  }
  for (int i = 0; i < v->boxes; i++) {
    const VBox *b = &v->box[i];
    float a = 1 / square(b->ax, b->az), c = 1 / square(b->bx, b->bz), x = b->ax * a, z = b->az * a, x2 = b->bx * c, z2 = b->bz * c, up = rise * (x + z), up2 = rise * (x2 + z2);
    g->box[i] = (Box){{b->x, b->z, b->low, b->high}, {x, z, 1 / (fabsf(up) < 1e-4f ? 1e-4f : up), 0}, {x2, z2, 1 / (fabsf(up2) < 1e-4f ? 1e-4f : up2), 0}};
  }
  for (int i = 0; i < v->actors; i++) if (v->actor[i].kind == 1 && on_screen(&v->actor[i])) person(&g->person[n++], &v->actor[i], cells);
  guards = n;
  int suits = 0;
  vg_set_draw(D_KNIFE, 0, 0, 0, 0);
  vg_set_draw(D_CASE, 0, 0, 0, 0);
  vg_set_draw(D_AGENT, 0, 0, 0, 0);
  vg_set_draw(D_BLADE, 0, 0, 0, 0);
  for (int i = 0; i < v->actors; i++) if (v->actor[i].kind != 1) {
    if (v->actor[i].who) vg_set_draw(D_CASE, I_PEOPLE + people_part[CASE].first, people_part[CASE].count, (uint32_t)n, 1);
    else if (v->actor[i].cutaway) { /* the agent comes before flying blood, which then leaves his colours alone */
      vg_set_draw(D_AGENT, I_PEOPLE + people_part[SUIT].first, people_part[SUIT].count, (uint32_t)n, 1);
      vg_set_draw(D_BLADE, I_PEOPLE + people_part[KNIFE].first, people_part[KNIFE].count, (uint32_t)n, 1);
    } else vg_set_draw(D_KNIFE, I_PEOPLE + people_part[KNIFE].first, people_part[KNIFE].count, (uint32_t)n, 1);
    person(&g->person[n++], &v->actor[i], cells);
    suits += v->actor[i].who || !v->actor[i].cutaway;
  }
  vg_set_draw(D_GUARDS, I_PEOPLE + people_part[GUARD].first, people_part[GUARD].count, 0, (uint32_t)guards);
  vg_set_draw(D_SUITS, I_PEOPLE + people_part[SUIT].first, people_part[SUIT].count, (uint32_t)guards, (uint32_t)suits);
  vg_region_dirty(R_ACTORS, 0, (uint32_t)(offsetof(People, person) + (size_t)n * sizeof(Person)));
}

/* ---- Everything else ---- */
static void things(Mask *ink) {
  /* Blood on the floor first: shadows fall on it, but not on drops. */
  VQuad *out = vg_region(R_QUADS);
  int n = 0, lying;
  for (int i = 0; i < v->spilt; i++) if (v->quad[i].h < 8400) out[n++] = v->quad[i];
  lying = n;
  for (int i = 0; i < v->quads; i++) if (i >= v->spilt || v->quad[i].h >= 8400) out[n++] = v->quad[i];
  vg_region_dirty(R_QUADS, 0, (uint32_t)((size_t)v->quads * sizeof(VQuad)));
  quads(D_DROPS, lying, v->spilt - lying);
  quads(D_THINGS, v->spilt, v->quads - v->spilt);
  quads(D_BLOOD, 0, lying);
  quads(D_QUADS, lying, v->quads - lying);
  for (int i = 0; i < v->quads; i++) {
    const VQuad *q = &v->quad[i];
    if (q->h + most(0, q->uh) + most(0, q->vh) < 8690) continue; /* too low to be outlined */
    mark(ink, q->x + least(0, q->ux) + least(0, q->vx) - 2, q->y + least(0, q->uy) + least(0, q->vy) - 2,
         q->x + most(0, q->ux) + most(0, q->vx) + 2, q->y + most(0, q->uy) + most(0, q->vy) + 2);
  }
}
static void discs(void) {
  Vec4 *d = vg_region(R_DISCS);
  for (int i = 0; i < v->tracers; i++) {
    const VTracer *t = &v->tracer[i];
    d[2 * (TRACERS + i)] = (Vec4){t->x0, t->y0, t->x1, t->y1};
    d[2 * (TRACERS + i) + 1] = (Vec4){t->alpha, 0, 0, 0};
  }
  int feet = 0;
  for (int i = 0; i < v->shadows; i++) {
    const VShadow *s = &v->shadow[i];
    d[2 * (SHADOWS + i)] = (Vec4){s->x, s->y, s->w, s->h};
    d[2 * (SHADOWS + i) + 1] = (Vec4){s->strength, 0, 0, 0};
    int near = 0; /* someone drawn before stands in it */
    for (int k = 0; k < i && v->shadow[k].who != s->who && !near; k++) near = fabsf(v->shadow[k].x - s->x) < v->shadow[k].w + s->w && fabsf(v->shadow[k].y - s->y) < v->shadow[k].h + s->h;
    if (!near) continue;
    d[2 * (FEET + feet)] = d[2 * (SHADOWS + i)];
    d[2 * (FEET + feet++) + 1] = (Vec4){s->strength, (float)(s->who + 1), 0, 0};
  }
  for (int i = 0; i < v->glows; i++) {
    const VGlow *g = &v->glow[i];
    d[2 * (GLOWS + i)] = (Vec4){g->x, g->y, g->size, g->size};
    d[2 * (GLOWS + i) + 1] = (Vec4){g->r / 255, g->g / 255, g->b / 255, g->hidden_above};
  }
  d[2 * RING] = (Vec4){v->tap_x, v->tap_y, v->outer + 3, (v->outer + 3) * .8f};
  vg_region_dirty(R_DISCS, 0, DISCS * 32);
  quads(D_SHADOWS, SHADOWS, v->shadows);
  quads(D_FEET, FEET, feet);
  quads(D_GLOWS, GLOWS, v->glows);
  quads(D_GLARE, GLOWS, v->glows);
  quads(D_RING, RING, v->lead > 0 || v->echo > 0);
  /* Rain, dust and shots share one run of quads: skip the kinds that are not there. */
  int first = v->raining ? 0 : DROPS + MOTES;
  quads(D_RAIN, first, DROPS + MOTES + v->tracers - first);
  quads(D_DUST, DROPS, v->dusty ? MOTES : 0);
}
void scene_frame(const View *view) {
  v = view;
  Frame *f = vg_region(R_FRAME);
  static Mask cells, ink;
  memset(&cells, 0, sizeof cells);
  building(f);
  f->slots[2] = v->selected ? v->selected + 1 : 0;
  f->slots[3] = v->mode == RIDING;
  f->cam = (Vec4){v->cx, v->cy, v->zoom, 1 - v->drop};
  f->foot = (Vec4){v->foot_x, v->foot_y, sqrtf(.157f) / v->zoom, v->drop > .18f ? 0 : 1};
  f->tone = (Vec4){v->lift, v->punch, v->flash, v->pressure};
  f->shove = (Vec4){v->hit, v->blast, v->push_x, v->push_y};
  f->tap = (Vec4){v->tap_x, v->tap_y, v->outer, v->inner};
  f->ring = (Vec4){v->lead, v->echo, v->width, v->thin};
  f->extra = (Vec4){v->strength, v->clock, v->span_x, v->span_z};
  vg_region_dirty(R_FRAME, 0, sizeof *f);
  int plain = !v->hit && !v->punch && !v->pressure && !v->blast && !v->drop, ride = v->drop > 0 || !f->foot.w, tiles = SLOTS_U * SLOTS_V * GRID * GRID;
  f->plain = (Vec4){(float)plain, (1 + .37f * v->punch) / (1 + .17f * v->punch), 1, (1 + .13f * v->punch) / (1 + .17f * v->punch)};
  quads(D_TILES, 0, plain ? tiles : 0);
  quads(D_HIT, 0, plain || ride ? 0 : tiles);
  quads(D_RIDE, 0, ride ? tiles : 0);
  torches(&(Ground){v, f->map.x, f->map.y, f->map.z, blocks});
  people(&cells);
  ink = cells;
  things(&ink);
  discs();
  VRect *r = vg_region(R_RECTS);
  int across = (int)(3.74f * v->zoom);
  memcpy(r + WORDS, v->rect, (size_t)v->rects * sizeof *r);
  int people_cells = cover(&cells, r + CAST), ink_cells = cover(&ink, r + OUTLINE), x = (int)at_x(4.91f, 4.47f);
  r[ROOM] = (VRect){(int16_t)most(0, x - across), (int16_t)most(0, at_y(1.7f, 2.5f, 1.5f)), (int16_t)least(VG_W, x + across), (int16_t)least(VG_H, at_y(8.2f, 0, 6.8f)), 0};
  vg_region_dirty(R_RECTS, WORDS * sizeof *r, (uint32_t)((size_t)v->rects * sizeof *r));
  vg_region_dirty(R_RECTS, CAST * sizeof *r, (uint32_t)((size_t)people_cells * sizeof *r));
  vg_region_dirty(R_RECTS, OUTLINE * sizeof *r, (uint32_t)((size_t)ink_cells * sizeof *r));
  vg_region_dirty(R_RECTS, ROOM * sizeof *r, sizeof *r);
  quads(D_WORDS, WORDS, v->rects);
  quads(D_CAST, CAST, v->actors ? people_cells : 0);
  quads(D_INK, OUTLINE, ink_cells);
  quads(D_ROOM, ROOM, v->map_room);
}

static uint32_t hash(uint32_t h) { h = (h ^ h >> 16) * 0x7feb352d; h = (h ^ h >> 15) * 0x846ca68b; return h ^ h >> 16; }
void scene_open(int workers, int helpers) {
  uint16_t *index = vg_range(VG_INDEX);
  for (int i = 0; i < QUADS; i++) for (int k = 0; k < 6; k++) index[i * 6 + k] = (uint16_t)(i * 4 + (const uint8_t[]){0, 1, 3, 0, 3, 2}[k]);
  uint32_t *mesh = vg_region(R_MESH);
  people_open(mesh, mesh + 32, index + I_PEOPLE);
  vg_dirty(VG_INDEX, 0, (uint32_t)(I_PEOPLE + people_part[CASE].first + people_part[CASE].count) * 2);
  vg_region_dirty(R_MESH, 0, vg_regions[R_MESH].bytes);
  uint8_t *paper = vg_region(R_PAPER);
  for (int y = 0; y < VG_H; y++) for (int x = 0; x < VG_W; x++) {
    float g = ((int)(hash((uint32_t)((y - VG_SAFE_TOP) * VG_W + x) * 31337u) >> 8 & 127) - 63) * .086f + ((x + y) & 1 ? 2.34f : -2.34f);
    paper[(uint32_t)y * vg_region_pitch(R_PAPER) + (uint32_t)x] = (uint8_t)lrintf((g / 16 + .5f) * 255);
  }
  vg_region_dirty(R_PAPER, 0, vg_regions[R_PAPER].bytes);
  torches_open();
  bake_open(workers, helpers);
}
