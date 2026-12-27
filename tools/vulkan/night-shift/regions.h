/* The arena and the draws of one Night Shift picture. */
#ifndef NIGHT_REGIONS_H
#define NIGHT_REGIONS_H
#include "bake.h"
#include "vg.h"
#include "view.h"
enum { R_FRAME, R_NIGHT, R_PAINT, R_HEIGHTS, R_PAPER, R_QUADS, R_RECTS, R_ACTORS, R_BEAMS, R_RAYS, R_CELLS, R_CURVE, R_MESH, R_DISCS };
enum { D_AGENT, D_BLADE, D_DROPS, D_GUARDS, D_SUITS, D_KNIFE, D_CASE, D_THINGS, /* the actor picture */
       D_TILES, D_HIT, D_RIDE, D_ROOM, D_FOG, D_FLAT, D_LIT, D_MIXED, D_NEAR, D_LIMIT, D_BLOOD, D_SHADOWS, D_QUADS, D_CAST, D_FEET, D_GLOWS, D_GLARE, D_RAIN, D_DUST, D_INK, D_RING, D_WORDS };
/* Records on the screen's rectangle and disc lists. */
enum { WORDS = 0, CAST = MAX_RECTS, CELLS = 1200, OUTLINE = CAST + CELLS, ROOM = OUTLINE + CELLS, CROSSED, MOST_CROSSED = 1200, RECTS = CROSSED + MOST_CROSSED };
enum { TRACERS = 0, SHADOWS = MAX_TRACERS, FEET = SHADOWS + MAX_SHADOWS, GLOWS = FEET + MAX_SHADOWS, RING = GLOWS + MAX_GLOWS, DISCS };
/* Index patterns, written once: quads, then the people. */
enum { QUADS = 7680, I_PEOPLE = QUADS * 6, MESH_POINTS = 6400 };

_Static_assert(RECTS <= QUADS && CELL_WORDS - NEAR_AT <= QUADS * NEAR_WORDS && MIXED_AT - LIT_AT <= QUADS * LIT_WORDS && LIT_AT - FLAT_AT <= QUADS * FLAT_WORDS, "every list needs the quad pattern");
_Static_assert(ABOVE == VG_SAFE_TOP && ALL_ROWS == VG_H, "draw.h draws the whole glass");
#define MIDDLE (VG_SAFE_TOP + VG_SAFE_H * .5f) /* the row the camera looks at: that of the part below the status icons */

typedef struct { float x, y, z, w; } Vec4;
/* Same order as frame.glsl. */
typedef struct {
  Vec4 map, wall;
  int32_t slots[4];
  Vec4 cam, foot, tone, shove, tap, ring, extra, plain;
} Frame;
/* Same order as actor.glsl and torch.glsl. */
typedef struct { Vec4 from, axis, more; } Light;
typedef struct { Vec4 at, x, z; } Box;
typedef struct {
  Vec4 bone[BONES][4];
  uint32_t pigment[12];
  Vec4 bounce, lamp, light;
  int32_t who[4];
  uint32_t near[4];
} Person;
typedef struct { Light light[MAX_ACTORS]; Box box[MAX_BOXES]; Person person[MAX_ACTORS]; } People;
typedef struct { Vec4 along, across, cone, light; } Beam;

/* The torches: torch.c. Texel = pixel * step + left or top; `blocks` tells what each tile of the wrapping window holds. */
typedef struct { const View *v; float step, left, top; Blocks (*blocks)[SLOTS_U]; } Ground;
void torches(const Ground *);
void torches_open(void);

void scene_open(int workers, int helpers);
void scene_frame(const View *);
extern int scene_everywhere; /* tests only: draw people and ink over the whole screen */
#endif
