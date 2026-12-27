/* The building, drawn once in ink at 88 texels a metre and kept in tiles. Workers bake ahead of the camera. */
#ifndef NIGHT_BAKE_H
#define NIGHT_BAKE_H
#include <stdint.h>
#include "shared.h"
/* Of each small block of a tile and one texel around it: the lowest and highest surface, how many slices of mist surfaces there hide (a bit for
 * each count), and whether ink lines cross it. */
typedef struct { uint16_t low[BLOCKS_V][BLOCKS_U], high[BLOCKS_V][BLOCKS_U], hides[BLOCKS_V][BLOCKS_U]; uint8_t line[BLOCKS_V][BLOCKS_U]; } Blocks;
/* A tile holds TILE_U x TILE_V texels and one more on every side, so it can be filtered alone. */
typedef struct {
  uint32_t night[TEX_V][TEX_U];  /* RGBA: colour by moonlight with its ink lines; alpha is the part of it the agent's own light adds to */
  uint32_t paint[TEX_V][TEX_U];  /* RGBA: painted colour as torch light shows it, see TORCH in shared.h; alpha is 1 less the strength of the ink line */
  uint16_t height[TEX_V][TEX_U]; /* in 1/2048 m above -4 m */
  Blocks blocks;
} Tile;
#define VOID_NIGHT 0x00140707u
#define VOID_PAINT 0xff000000u
/* Prepares the memory and starts the workers. The first `helpers` of them stop after bake_opened(). */
void bake_open(int workers, int helpers);
void bake_opened(void); /* the first picture has its tiles */
/* Where the camera looks, in texels: the floor on show, and the one to have ready next. */
void bake_aim(int level, float u, float v, int next, float next_u, float next_v);
/* Copies a tile out. A missing one is baked now when `wait` is set; otherwise 0 comes back. */
int bake_copy(int level, int tu, int tv, int wait, Tile *out);
void bake_origin(int level, float at[2]); /* texel of the world's origin */
extern int bake_plain;    /* tests only: the art without the page's tone, like the reference's full720 pictures */
int bake_idle(void);                      /* nothing left to do */
#endif
