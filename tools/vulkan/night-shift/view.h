/* What one picture of Night Shift holds: written by the game's own code (draw.h), read by scene.c.
 * Only 32-bit fields: the two sides are compiled for different pointer sizes. Lengths are phone pixels or metres. */
#ifndef NIGHT_VIEW_H
#define NIGHT_VIEW_H
#include <stdint.h>
enum { MAX_QUADS = 5000, MAX_ACTORS = 12, MAX_SHADOWS = 128, MAX_GLOWS = 48, MAX_TRACERS = 8, MAX_RECTS = 4000, MAX_BOXES = 64, MAX_DOORS = 32, MAX_SOLIDS = 240,
       BONES = 16, TOOL = 13, BLADE, HELD };
enum { UPRIGHT, SPILT, ALONE }; /* what a quad is: a door, blood (always first), the lift, which the ride's dark leaves alone */
enum { ABOVE = 72, ALL_ROWS = 1600 }; /* rows of the picture under the status icons, and in all: y counts from the top of the glass */
typedef struct { float x, y, z; } Vec3;
typedef struct { Vec3 p, x, y, z; } Bone;
typedef struct { float x, y, h, ux, uy, uh, vx, vy, vh; uint32_t color; int32_t place; } VQuad; /* one corner and two edges; h in 1/2048 m above -4 m */
typedef struct {
  Bone bone[BONES];
  uint32_t pigment[10], lit[2];
  Vec3 bounce, lamp, at;
  float under, lantern, key, red;
  int32_t who, kind, cutaway, near[MAX_ACTORS], near_count;
} VActor;
typedef struct { Vec3 from, axis; float gain, alarm, spread, range; } VLight;
typedef struct { VLight light; float x, z, dx, dz; int32_t l, t, r, b; } VBeam; /* the rectangle it may touch */
typedef struct { float x, y, w, h, strength; int32_t who; } VShadow; /* one person's come together, the last person's first */
typedef struct { float x, y, size, r, g, b, hidden_above; } VGlow; /* a lamp is hidden when something higher covers its centre */
typedef struct { float x0, y0, x1, y1, alpha; } VTracer;
typedef struct { int16_t x0, y0, x1, y1; uint32_t color; } VRect;
typedef struct { float x, z, low, high, ax, az, bx, bz; } VBox; /* something upright that can hide a person: foot, heights, half width and half depth as vectors */
typedef struct { float l, t, r, b; } VSolid;
typedef struct { float x, z, open; int32_t side; } VLeaf;
typedef struct {
  int32_t mode, level, quads, spilt, actors, beams, shadows, glows, tracers, rects, boxes, solids, leaves, map_room, raining, dusty, selected, arriving;
  float cx, cy, zoom, foot_x, foot_y, drop, clock, span_x, span_z, landing_x;
  float lift, punch, flash, pressure, blast, push_x, push_y, hit, strength;
  float tap_x, tap_y, outer, inner, lead, echo, width, thin; /* tap rings; lead and echo are 0 without one */
  VLight light[MAX_ACTORS];
  VActor actor[MAX_ACTORS];
  VBeam beam[MAX_ACTORS];
  VShadow shadow[MAX_SHADOWS];
  VGlow glow[MAX_GLOWS];
  VTracer tracer[MAX_TRACERS];
  VBox box[MAX_BOXES];
  VLeaf leaf[MAX_DOORS];
  VSolid solid[MAX_SOLIDS];
  VQuad quad[MAX_QUADS];
  VRect rect[MAX_RECTS];
} View;
const View *sim_view(void); /* one call per picture, as in the reference: it also sets where a tap lands */

/* The game itself. */
enum { RUNNING, PAUSED, LOST, RIDING, WON };
enum { S_MODE, S_LEVEL, S_MUTE, S_HP, S_KILLS, S_ALARMS, S_TAPPED, S_SAVED_KILLS, S_SAVED_ALARMS, S_SAVED_SECONDS };
void size(int w, int h);
void density(float pixels_per_point);
void boot(int floor, int muted);
void restore(int kills, int alarms, int seconds);
void contact(int kind, float x, float y);
void advance(float dt);
int status(int key);
void pauseGame(void);
void togglePause(void);
int16_t *audio(int count, int rate);
uint32_t sim_hash(void);
#endif
