#include "bake.h"
enum { STEP = TEX_U + 3, ROWS = TEX_V + 3 }; /* a tile being painted, with the neighbours its lines depend on */
#include "art.h" /* the reference's ink wash */
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>
/* KEEP: the tiles around the camera (340) and those the lift will show (200). FLOORS_BYTES: what all five floors take, and room to grow a list. */
enum { LEVELS = 5, ACROSS = MW / TILE_U + 2, DOWN = MH / TILE_V + 2, KEEP = 560, MOST_WORKERS = 4, FACES = 65536, FLOORS_BYTES = 16 << 20, FLOORS_ROOM = FLOORS_BYTES + (4 << 20) };
typedef struct { Screen p, u, v; U c; } Face;
typedef struct {
  int level, wide, deep, count;
  Face *face;
  uint32_t *start, *list; /* faces of each tile, in painting order */
  float roof[640 * 512];
  U tint[3][256];
} Floor;
typedef struct { Tile *tile; int state; } Place;
enum { NONE, BUSY, READY };
static Floor *floors[LEVELS], *building;
static Place places[LEVELS][DOWN][ACROSS];
static struct { int level; float u, v; } eye[2] = {{-1, 0, 0}, {-1, 0, 0}}; /* where the camera looks, and where it will look next */
/* On the phone a system call or a new page of memory can wait for a whole picture of the GPU. So nothing here asks the system for anything
 * once play has started: threads meet in memory, and tiles and floors live in memory touched beforehand. */
static atomic_flag lock = ATOMIC_FLAG_INIT, build_lock = ATOMIC_FLAG_INIT;
static atomic_uint looks; /* counts bake_aim() */
static Tile *pool, *spare[KEEP];
static int spares;
static uint8_t *ground, *ground_end;
static void breathe(void) {
#ifdef VIOLET_MESH_PHONE
  __asm__ volatile("isb");
#else
  sched_yield();
#endif
}
static void hold(atomic_flag *f) { while (atomic_flag_test_and_set_explicit(f, memory_order_acquire)) breathe(); }
static void let_go(atomic_flag *f) { atomic_flag_clear_explicit(f, memory_order_release); }
static void nap(long ms) { nanosleep(&(struct timespec){0, ms * 1000000}, NULL); }
static void *take(size_t bytes) { /* zeroed; floors are never given back */
  uint8_t *p = ground;
  ground += (bytes + 63) & ~(size_t)63;
  return ground <= ground_end ? p : calloc(1, bytes);
}

void art_build(int);
int art_size(int side);
const float *art_roof(void);
void art_face(float x, float y, float h, float ux, float uy, float uh, float vx, float vy, float vh, U c) {
  Floor *f = building;
  if (f->count == FACES) abort(); /* the largest floor has 56,925 */
  f->face[f->count++] = (Face){{x, y, h}, {ux, uy, uh}, {vx, vy, vh}, c};
}
/* The tiles a face reaches, with the texels around each. */
static void reach(const Face *f, int out[4]) {
  float l = f->p.x + min(0, f->u.x) + min(0, f->v.x), r = f->p.x + max(0, f->u.x) + max(0, f->v.x) + 1;
  float t = f->p.y + min(0, f->u.y) + min(0, f->v.y), b = f->p.y + max(0, f->u.y) + max(0, f->v.y) + 1;
  out[0] = (int)max(0, (l - 4) / TILE_U); out[1] = (int)max(0, (t - 4) / TILE_V);
  out[2] = (int)min(ACROSS - 1, (r + 4) / TILE_U); out[3] = (int)min(DOWN - 1, (b + 4) / TILE_V);
  if (r < 0) out[2] = -1;
  if (b < 0) out[3] = -1;
}
static Floor *floor_of(int n) {
  Floor *f = __atomic_load_n(&floors[n], __ATOMIC_ACQUIRE);
  if (f) return f;
  hold(&build_lock);
  if (!(f = floors[n])) {
    f = building = take(sizeof *f);
    f->face = (Face *)ground; /* the list grows into free room, then keeps what it used */
    art_build(n);
    take(sizeof(Face) * (size_t)f->count);
    level = n; /* palette() mixes this floor's inks */
    palette();
    f->level = n; f->wide = art_size(0); f->deep = art_size(1);
    memcpy(f->roof, art_roof(), sizeof f->roof);
    memcpy(f->tint, tintTable, sizeof tintTable);
    f->start = take((ACROSS * DOWN + 2) * sizeof *f->start);
    int r[4];
    for (int i = 0; i < f->count; i++) {
      reach(&f->face[i], r);
      for (int y = r[1]; y <= r[3]; y++) for (int x = r[0]; x <= r[2]; x++) f->start[y * ACROSS + x + 2]++;
    }
    for (int i = 2; i < ACROSS * DOWN + 2; i++) f->start[i] += f->start[i - 1];
    f->list = take(sizeof *f->list * (f->start[ACROSS * DOWN + 1] + 1));
    for (int i = 0; i < f->count; i++) {
      reach(&f->face[i], r);
      for (int y = r[1]; y <= r[3]; y++) for (int x = r[0]; x <= r[2]; x++) f->list[f->start[y * ACROSS + x + 1]++] = (uint32_t)i;
    }
    __atomic_store_n(&floors[n], f, __ATOMIC_RELEASE);
  }
  let_go(&build_lock);
  return f;
}
static int blank(const Floor *f, int tu, int tv) {
  return tu < 0 || tv < 0 || tu >= ACROSS || tv >= DOWN || f->start[tv * ACROSS + tu] == f->start[tv * ACROSS + tu + 1];
}
static float over(const Floor *f, float x, float z) {
  int i = (int)((x + 4) * 16), j = (int)((z + 4) * 16);
  return (U)i < 640 && (U)j < 512 ? f->roof[j * 640 + i] : -.3f;
}
int bake_plain;
static const float inked[3] = {0, .465f, .684f}; /* strength of a line: how much of the ink wins */
static U mixed(U c, int ink, float line) { return (U)(c + (ink - (float)c) * line + .5f); }
static uint8_t hidden[1 << 14]; /* slices of mist below a height */
static void survey(Tile *t) {
  for (int j = 0; j < BLOCKS_V; j++) for (int i = 0; i < BLOCKS_U; i++) {
    int low = 65535, high = 0, line = 0, hides = 0;
    for (int y = BLOCK_V(j); y < BLOCK_V(j + 1) + 2; y++) for (int x = i * 9; x < i * 9 + 11; x++) {
      int h = t->height[y][x];
      low = h < low ? h : low; high = h > high ? h : high;
      line |= t->paint[y][x] >> 24 != 255;
      hides |= 1 << hidden[h];
    }
    t->blocks.low[j][i] = (uint16_t)low; t->blocks.high[j][i] = (uint16_t)high; t->blocks.line[j][i] = (uint8_t)line; t->blocks.hides[j][i] = (uint16_t)hides;
  }
}
static void bake(const Floor *f, int tu, int tv, Tile *out) {
  static _Thread_local U scene[ROWS * STEP];
  static _Thread_local int16_t alt[ROWS * STEP];
  static const float around[8][2] = {{1, 0}, {SQ, SQ}, {0, 1}, {-SQ, SQ}, {-1, 0}, {-SQ, -SQ}, {0, -1}, {SQ, -SQ}};
  const int left = tu * TILE_U - 2, top = tv * TILE_V - 2;
  memset(scene, 0, sizeof scene);
  memset(alt, 0, sizeof alt);
  for (uint32_t n = f->start[tv * ACROSS + tu]; n < f->start[tv * ACROSS + tu + 1]; n++) { /* the reference's quad(), clipped to this tile */
    const Face *q = &f->face[f->list[n]];
    Screen p = q->p, u = q->u, v = q->v;
    float inv = 1 / (u.x * v.y - u.y * v.x), ax = v.y * inv, bx = -u.y * inv, ay = -v.x * inv, by = u.x * inv;
    int l = (int)max(left, p.x + min(0, u.x) + min(0, v.x)), r = (int)min(left + STEP, p.x + max(0, u.x) + max(0, v.x) + 1);
    int t = (int)max(top, p.y + min(0, u.y) + min(0, v.y)), b = (int)min(top + ROWS, p.y + max(0, u.y) + max(0, v.y) + 1);
    float hh = (p.h + 4) * 2048, du = u.h * 2048, dv = v.h * 2048;
    if (l < left) l = left; /* min and max round towards zero past the map's edge */
    if (t < top) t = top;
    for (int y = t; y < b; y++) {
      float a0 = (l + .5f - p.x) * ax + (y + .5f - p.y) * ay, k0 = (l + .5f - p.x) * bx + (y + .5f - p.y) * by;
      U *row = scene + (y - top) * STEP + l - left;
      int16_t *high = alt + (y - top) * STEP + l - left;
      for (int i = 0; i < r - l; i++) {
        float a = a0 + i * ax, k = k0 + i * bx;
        int h = (int)(hh + a * du + k * dv), in = (a >= -.0004f) & (a <= 1.0004f) & (k >= -.0004f) & (k <= 1.0004f) & (h >= high[i]);
        row[i] = in ? q->c : row[i];
        high[i] = in ? (int16_t)h : high[i];
      }
    }
  }
  const float mx = MW / 2 - SC * SQ * (f->wide - f->deep) * .5f, my = MH / 2 - SC * (f->wide + f->deep) * .5f * SQ * EL;
  for (int j = 0; j < TEX_V; j++) for (int i = 0; i < TEX_U; i++) {
    int k = (j + 1) * STEP + i + 1, x0 = left + 1 + i, y0 = top + 1 + j, c = (int)scene[k], side = (c >> 24) & 3, h = alt[k];
    if (!c) { out->night[j][i] = VOID_NIGHT; out->paint[j][i] = VOID_PAINT; out->height[j][i] = 0; continue; }
    float y = h / 2048.f - 4;
    V p = inverse((x0 + .5f - mx) / SC, (y0 + .5f - my) / SC, y);
    int in = p.x > 0 && p.x < f->wide && p.z > 0 && p.z < f->deep;
    if (side == 1) p.z += .06f;
    if (side == 2) p.x += .06f;
    float closed = 0;
    for (int n = 0; n < 8; n++) {
      float dx = around[n][0], dz = around[n][1];
      closed += sat((over(f, p.x + dx * .14f, p.z + dz * .14f) - y) * 5) + .79f * sat((over(f, p.x + dx * .56f, p.z + dz * .56f) - y) * 1.8f);
    }
    float open = (1 - closed * .056f) * (side == 2 ? .61f : side == 1 ? .77f : 1);
    U paint = press(scene, alt, f->level, y0 * MW + x0, (U)c, side, y, p.x, p.z, open, !in, k);
    int lit = (c & LIT) != 0, type = lit ? 128 : !side && y > .245f ? 1 : side ? 2 : 0;
    if (!lit && !bake_plain) {
      /* The ink rule compares neighbouring texels. In the page's coarser art it darkens every upright face and most raised edges;
       * at this detail it leaves only the hatching. These are the page's averages, equal within 3% on all five floors. */
      float tone = side ? .44f : y > .245f ? .925f : 1;
      paint = rgb(R(paint) * tone, G(paint) * tone, B(paint) * tone);
    }
    U m = moon(f->tint, f->level, paint, type, h);
    int right = h - alt[k + 1], down = h - alt[k + STEP], line = h < 8690 ? 0 : right > 230 || down > 251 ? 2 : right > 105 || down > 103 ? 1 : 0;
    float ink = inked[line];
    U g = mixed(G(m), INK_G, ink);
    /* Light multiplies what the line leaves of the colour, not the line. */
    U share = lit || !h ? 0 : line ? (U)min(255, G(m) * (1 - ink) / g * 255 + .5f) : 255;
    out->night[j][i] = share << 24 | mixed(B(m), INK_B, ink) << 16 | g << 8 | mixed(R(m), INK_R, ink);
    out->paint[j][i] = (U)((1 - ink) * 255 + .5f) << 24 | (U)(B(paint) * TORCH_B + .5) << 16 | (U)(G(paint) * TORCH_G + .5) << 8 | (U)(R(paint) * TORCH_R + .5);
    out->height[j][i] = (uint16_t)h;
  }
  survey(out);
}

/* How far a tile is from what the camera shows now (0) or next (1), measured so that the screen is a square of about 460. */
enum { AROUND = 630, ARRIVAL = 510 }; /* how much of each to have ready */
static float away(int which, int level, int tu, int tv) {
  if (level != eye[which].level) return 1e12f;
  float u = absf((tu + .5f) * TILE_U - eye[which].u), v = absf((tv + .5f) * TILE_V - eye[which].v) * .593f;
  return max(u, v);
}
/* The tile that matters least, and how much that is on the first scale. With the lock. */
static Place *least_of_all(float *much) {
  Place *worst = 0;
  *much = 0;
  for (int m = 0; m < LEVELS; m++) for (int y = 0; y < DOWN; y++) for (int x = 0; x < ACROSS; x++) if (places[m][y][x].state == READY) {
    float d = min(away(0, m, x, y), away(1, m, x, y) + AROUND - ARRIVAL);
    if (d > *much) { *much = d; worst = &places[m][y][x]; }
  }
  return worst;
}
/* The next tile worth baking: around the camera, then what the lift will show, then the rest of this floor. Called with the lock held. */
static int choose(int *level, int *tu, int *tv) {
  for (int pass = 0; pass < 3; pass++) {
    int n = eye[pass == 1].level;
    if (n < 0) continue;
    const Floor *f = __atomic_load_n(&floors[n], __ATOMIC_ACQUIRE);
    if (!f) { *level = n; *tu = -1; return 1; }
    float best = pass == 0 ? AROUND : pass == 1 ? ARRIVAL : 1e12f;
    int found = 0;
    for (int y = 0; y < DOWN; y++) for (int x = 0; x < ACROSS; x++) {
      if (places[n][y][x].state != NONE || blank(f, x, y)) continue;
      float d = away(pass == 1, n, x, y);
      if (d < best) { best = d; *level = n; *tu = x; *tv = y; found = 1; }
    }
    if (!found) continue;
    if (spares) return 1;
    if (pass == 2) return 0;
    /* Full: something that matters less must go. Tiles of the first two kinds alone never fill the memory. */
    float most;
    Place *worst = least_of_all(&most);
    if (worst && most > AROUND + 32) {
      spare[spares++] = worst->tile;
      *worst = (Place){0};
      return 1;
    }
  }
  return 0;
}
/* A tile to bake into. With the lock. One that is needed at once may take the place of the farthest. */
static Tile *room_for_one(void) {
  if (spares) return spare[--spares];
  float much;
  Place *worst = least_of_all(&much); /* at most MOST_WORKERS + 1 tiles are not READY, so there is one */
  Tile *t = worst->tile;
  *worst = (Place){0};
  return t;
}
/* Bakes one place with the lock released meanwhile. */
static void fill(int level, int tu, int tv) {
  Place *p = &places[level][tv][tu];
  p->state = BUSY;
  Tile *t = room_for_one();
  let_go(&lock);
  bake(floor_of(level), tu, tv, t);
  hold(&lock);
  *p = (Place){t, READY};
}
static int workers, resting;
static atomic_int opened;
static void *worker(void *helps) {
  unsigned seen = 0;
  long rest = 8;
  hold(&lock);
  while (!helps || !atomic_load(&opened)) {
    int n, u, v;
    if (choose(&n, &u, &v)) {
      if (u >= 0) fill(n, u, v);
      else { let_go(&lock); floor_of(n); hold(&lock); }
      rest = 8;
      continue;
    }
    /* Looks again by itself: waking it would cost the frame a system call. While no pictures are drawn it looks less and less often. */
    resting++;
    let_go(&lock);
    unsigned now = atomic_load(&looks);
    rest = now != seen ? 8 : min(rest * 2, 256);
    seen = now;
    nap(rest);
    hold(&lock);
    resting--;
  }
  workers--;
  let_go(&lock);
  return NULL;
}
void bake_open(int count, int helpers) {
  if (pool) return;
  for (int h = 0; h < 1 << 14; h++) hidden[h] = (uint8_t)clamp(__builtin_ceilf((h / 2048.f - 4 - (float)FIRST) / (float)SLICE), 0, SLICES);
  pool = malloc(KEEP * sizeof *pool);
  ground = calloc(1, FLOORS_ROOM);
  if (!pool || !ground) abort();
  ground_end = ground + FLOORS_ROOM;
  ground = (uint8_t *)(((uintptr_t)ground + 63) & ~(uintptr_t)63);
  for (volatile uint8_t *p = (uint8_t *)pool; p < (uint8_t *)(pool + KEEP); p += 4096) *p = 0;
  for (volatile uint8_t *p = ground; p < ground + FLOORS_BYTES; p += 4096) *p = 0;
  while (spares < KEEP) { spare[spares] = pool + KEEP - 1 - spares; spares++; }
  if (count > MOST_WORKERS) count = MOST_WORKERS;
  pthread_t t;
  hold(&lock);
  for (int i = 0; i < count; i++) if (!pthread_create(&t, NULL, worker, i < helpers ? &opened : NULL)) { workers++; pthread_detach(t); }
  let_go(&lock);
}
void bake_opened(void) { atomic_store(&opened, 1); }
void bake_aim(int level, float u, float v, int next, float next_u, float next_v) {
  hold(&lock);
  eye[0].level = level; eye[0].u = u; eye[0].v = v;
  eye[1].level = next; eye[1].u = next_u; eye[1].v = next_v;
  let_go(&lock);
  atomic_fetch_add(&looks, 1);
}
int bake_copy(int level, int tu, int tv, int wait, Tile *out) {
  if (!wait && !__atomic_load_n(&floors[level], __ATOMIC_ACQUIRE)) return 0;
  const Floor *f = floor_of(level);
  if (blank(f, tu, tv)) {
    memset(out, 0, sizeof *out);
    for (int y = 0; y < TEX_V; y++) for (int x = 0; x < TEX_U; x++) { out->night[y][x] = VOID_NIGHT; out->paint[y][x] = VOID_PAINT; }
    for (int j = 0; j < BLOCKS_V; j++) for (int i = 0; i < BLOCKS_U; i++) out->blocks.hides[j][i] = 1; /* none */
    return 1;
  }
  Place *p = &places[level][tv][tu];
  hold(&lock);
  while (wait && p->state != READY) if (p->state == NONE) fill(level, tu, tv); else { let_go(&lock); breathe(); hold(&lock); }
  int ready = p->state == READY;
  if (ready) memcpy(out, p->tile, sizeof *out);
  let_go(&lock);
  return ready;
}
void bake_origin(int level, float at[2]) {
  static const int size[LEVELS][2] = {{26, 18}, {32, 16}, {28, 22}, {28, 22}, {30, 18}};
  at[0] = MW / 2 - SC * SQ * (size[level][0] - size[level][1]) * .5f;
  at[1] = MH / 2 - SC * (size[level][0] + size[level][1]) * .5f * SQ * EL;
}
int bake_idle(void) {
  hold(&lock);
  int n, u, v, idle = resting == workers && !choose(&n, &u, &v);
  let_go(&lock);
  return idle;
}
