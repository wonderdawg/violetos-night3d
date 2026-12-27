/* The character meshes and what guards carry, packed once for actor.vert. */
#include "regions.h"
#include <math.h>
#include <string.h>
typedef struct { int16_t x, y, z; int8_t nx, ny, nz; } Weighted;
typedef struct { Weighted a, b; uint8_t i, j, t, material, occlusion; } Bind;
#include "cast.h"
#include "people.h"
Span people_part[PARTS];
static uint32_t *point, *kit;
static uint16_t *corner;
static int points, colors;

static uint32_t pair(int a, int b) { return (uint32_t)(a & 0xffff) | (uint32_t)b << 16; }
static void put(const Bind *b) {
  uint32_t *p = point + 6 * points++;
  p[0] = pair(b->a.x, b->a.y); p[1] = (uint16_t)b->a.z | (uint32_t)(uint8_t)b->a.nx << 16 | (uint32_t)(uint8_t)b->a.ny << 24;
  p[2] = pair(b->b.x, b->b.y); p[3] = (uint16_t)b->b.z | (uint32_t)(uint8_t)b->b.nx << 16 | (uint32_t)(uint8_t)b->b.ny << 24;
  p[4] = (uint8_t)b->a.nz | (uint32_t)(uint8_t)b->b.nz << 8 | (uint32_t)b->t << 16 | (uint32_t)b->occlusion << 24;
  p[5] = b->i | (uint32_t)b->j << 4 | (uint32_t)b->material << 8;
}
/* Only faces turned to the eye are drawn. Parts one can see into, or that are thin, show both sides. */
static int both;
static void triangle(int a, int b, int c) {
  *corner++ = (uint16_t)a; *corner++ = (uint16_t)b; *corner++ = (uint16_t)c;
  if (both) { *corner++ = (uint16_t)a; *corner++ = (uint16_t)c; *corner++ = (uint16_t)b; }
}
/* Marks the points within `rings` triangles of an open side: at a hem, a collar or a flap one sees the inside. */
static uint8_t open_at[4096];
static uint32_t place(const Bind *b) { return ((uint32_t)(uint16_t)b->a.x * 0x9e3779b1u ^ (uint32_t)(uint16_t)b->a.y * 0x85ebca6bu ^ (uint32_t)(uint16_t)b->a.z * 0xc2b2ae35u) + b->i; }
static void openings(const Bind *b, int count, const uint16_t *ix, int indices, int rings) {
  static struct { uint32_t side; int triangles; } seen[1 << 15]; /* sides by a hash of both ends; an open one belongs to one triangle */
  memset(seen, 0, sizeof seen);
  memset(open_at, 0, sizeof open_at);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < indices; i++) {
    int p = ix[i], q = ix[i % 3 == 2 ? i - 2 : i + 1];
    uint32_t side = (place(b + p) + place(b + q)) | 1, at = side * 0x9e3779b1u >> 17;
    while (seen[at].side && seen[at].side != side) at = (at + 1) & 0x7fff;
    seen[at].side = side;
    if (!pass) seen[at].triangles++;
    else if (seen[at].triangles == 1) open_at[p] = open_at[q] = 1;
  }
  for (int n = 1; n <= rings; n++) {
    for (int p = 0; p < count; p++) if (open_at[p] == n) for (int q = 0; q < count; q++) if (!open_at[q] && place(b + q) == place(b + p)) open_at[q] = (uint8_t)n; /* points at one place */
    if (n < rings) for (int i = 0; i < indices; i++) if (open_at[ix[i]] == n) for (int k = 0; k < 3; k++) if (!open_at[ix[i - i % 3 + k]]) open_at[ix[i - i % 3 + k]] = (uint8_t)(n + 1);
  }
}
static void skin(const Bind *b, int count, const uint16_t *ix, int indices, int rings) {
  int first = points, whole = both;
  if (rings) openings(b, count, ix, indices, rings);
  for (int i = 0; i < count; i++) put(b + i);
  for (int i = 0; i < indices; i += 3) both = whole || (rings && (open_at[ix[i]] || open_at[ix[i + 1]] || open_at[ix[i + 2]])), triangle(first + ix[i], first + ix[i + 1], first + ix[i + 2]);
  both = whole;
}
#define SKIN(m, rings) skin(m##Points, sizeof m##Points / sizeof(Bind), m##Faces, sizeof m##Faces / 2, rings)
static Vec3 sum(Vec3 a, Vec3 b, float s) { return (Vec3){a.x + b.x * s, a.y + b.y * s, a.z + b.z * s}; }
static float dot3(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec3 cross3(Vec3 a, Vec3 b) { return (Vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static Vec3 unit3(Vec3 a) { return sum((Vec3){0, 0, 0}, a, 1 / sqrtf(fmaxf(dot3(a, a), 1e-5f))); }
static int joint;
static void solid(Vec3 p, Vec3 n, int material) {
  Bind b = {{(int16_t)lrintf(p.x * 1e4f), (int16_t)lrintf(p.y * 1e4f), (int16_t)lrintf(p.z * 1e4f), (int8_t)lrintf(n.x * 126), (int8_t)lrintf(n.y * 126), (int8_t)lrintf(n.z * 126)},
            {0}, (uint8_t)joint, 0, 255, (uint8_t)material, 154};
  put(&b);
}
static int dye(uint32_t c) { kit[colors] = c; return KIT_COLORS + colors++; }
/* The reference's sweep(): rings of an elliptical tube, here in the space of the bone that carries it. */
typedef struct { Vec3 p; float w, h; int material; } Ring;
static void sweep(const Ring *v, int count, Vec3 across, int n) {
  int first = points;
  for (int j = 0; j < count; j++) {
    Ring a = v[j], prev = v[j ? j - 1 : 0], next = v[j + 1 < count ? j + 1 : j];
    Vec3 t = unit3(sum(next.p, prev.p, -1));
    if (fabsf(dot3(t, across)) > .97f) across = fabsf(t.z) < .81f ? (Vec3){0, 0, 1} : (Vec3){1, 0, 0};
    Vec3 z = unit3(cross3(t, across));
    across = cross3(z, t);
    float ds = 1 / fmaxf(.012f, dot3(t, sum(next.p, prev.p, -1))), dw = fminf(fmaxf((next.w - prev.w) * ds, -3), 3), dh = fminf(fmaxf((next.h - prev.h) * ds, -3), 3);
    for (int k = 0; k < n; k++) {
      float c = cosf(6.2831853f * k / n), s = sinf(6.2831853f * k / n);
      Vec3 normal = sum(sum((Vec3){0, 0, 0}, across, c * a.h), z, s * a.w);
      solid(sum(sum(a.p, across, c * a.w), z, s * a.h), unit3(sum(normal, t, -(c * c * dw * a.h + s * s * dh * a.w))), a.material);
      if (!j) continue;
      int i = k ? k - 1 : n - 1, here = first + j * n, was = here - n;
      triangle(was + i, was + k, here + k);
      triangle(was + i, here + k, here + i);
    }
  }
}
static const Vec3 X = {1, 0, 0}, Y = {0, 1, 0};
static void taper(Vec3 a, Vec3 b, float w, float h, uint32_t c) {
  int m = c < KIT_COLORS ? (int)c : dye(c);
  both = 1;
  sweep((Ring[]){{a, w, w, m}, {b, h, h, m}}, 2, X, 6);
  both = 0;
}
static void oval(Vec3 a, float w, float h, float d, uint32_t c) {
  int m = dye(c);
  sweep((Ring[]){{sum(a, Y, -h), .001f, .001f, m}, {sum(a, Y, -h * .63f), .802f * w, .791f * d, m}, {a, w, d, m}, {sum(a, Y, h * .63f), .8f * w, .79f * d, m}, {sum(a, Y, h), .001f, .001f, m}}, 5, X, 8);
}
#define V(...) ((Vec3){__VA_ARGS__})
static void part(int n, const uint16_t *base) { people_part[n].first = (uint32_t)(corner - base); }
static void parts_end(int n, const uint16_t *base) { people_part[n].count = (uint32_t)(corner - base) - people_part[n].first; }
void people_open(uint32_t *colors_out, uint32_t *mesh, uint16_t *index) {
  enum { HIPS, CHEST, HEAD };
  const uint32_t lit = 0x8000000;
  const uint16_t *base = index;
  kit = colors_out; point = mesh; corner = index; points = colors = 0;
  /* Skin is listed twice: a guard is drawn uniform first, as in the reference. What a wall shows of him is what came first. */
  part(SUIT, base);
  SKIN(jacket, 3);
  const uint16_t *skin_from = corner;
  SKIN(face, 0); SKIN(hands, 0);
  both = 1;
  SKIN(hair, 0); SKIN(shoes, 0);
  both = 0;
  parts_end(SUIT, base);
  size_t skin_count = (size_t)(corner - skin_from);
  part(GUARD, base);
  SKIN(uniform, 2);
  memcpy(corner, skin_from, skin_count * sizeof *corner);
  corner += skin_count;
  joint = HEAD;
  oval(V(0, .188f, .029f), .105f, .094f, .128f, 0x434436);
  oval(V(0, .174f, .151f), .021f, .019f, .006f, 0xbb985b);
  oval(V(0, .158f, .142f), .098f, .012f, .093f, 0x4a4434);
  joint = HIPS;
  both = 1;
  sweep((Ring[]){{V(0, .055f, .011f), .185f, .131f, dye(0x1e1915)}, {V(0, .067f, .011f), .19f, .134f, dye(0x363128)}, {V(0, .113f, .009f), .187f, .133f, dye(0x312e27)}}, 3, X, 14);
  both = 0;
  oval(V(0, .088f, .139f), .042f, .029f, .011f, 0x967b52);
  for (int j = -1; j <= 1; j += 2) {
    joint = CHEST;
    oval(V(j * .143f, .306f, .023f), .057f, .02f, .063f, 0x4a4331);
    oval(V(j * .088f, .141f, .169f), .055f, .057f, .021f, 0x504c3d);
    taper(V(j * .129f, .318f, .026f), V(j * .131f, .17f, -.083f), .022f, .028f, 0x2a281e);
    taper(V(j * .129f, .318f, .026f), V(j * .113f, .152f, .155f), .025f, .032f, 0x3d392b);
    joint = HIPS;
    oval(V(j * .162f, .102f, 0), .056f, .079f, .068f, 0x232020);
  }
  joint = TOOL;
  taper(V(0, -.167f, 0), V(0, .169f, 0), .044f, .036f, 0x191c1e);
  taper(V(0, .146f, 0), V(0, .214f, 0), .032f, .049f, 0x28292a);
  joint = HELD;
  oval(V(0, .218f, 0), .044f, .014f, .046f, lit | 0xfff5d8);
  parts_end(GUARD, base);
  part(KNIFE, base);
  joint = TOOL;
  taper(V(0, -.096f, 0), V(0, .058f, 0), .019f, .017f, 0x131619);
  taper(V(0, .058f, 0), V(0, .322f, 0), .012f, .004f, 10); /* the bevel catches a highlight even when the broad face is edge-on */
  joint = BLADE;
  int e = points;
  solid(V(.028f, .058f, 0), Y, 11); solid(V(-.029f, .058f, 0), Y, 10); solid(V(0, .322f, 0), Y, 10); solid(V(-.024f, .248f, 0), Y, 10);
  both = 1;
  triangle(e, e + 1, e + 2);
  triangle(e + 1, e + 2, e + 3);
  parts_end(KNIFE, base);
  part(CASE, base);
  joint = HELD;
  sweep((Ring[]){{V(0, -.365f, 0), .049f, .207f, dye(0x291c15)}, {V(0, -.223f, 0), .071f, .221f, dye(0x4f3726)}, {V(0, -.076f, 0), .068f, .214f, dye(0x493227)}, {V(0, -.059f, 0), .039f, .177f, dye(0x2b2119)}}, 4, X, 10);
  both = 0;
  taper(V(0, -.112f, 0), V(0, 0, 0), .013f, .013f, 0x322622);
  parts_end(CASE, base);
  people_part[PARTS - 1].count = (uint32_t)points;
}
