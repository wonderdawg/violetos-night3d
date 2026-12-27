/* Sizes and places both C and the shaders use. */
#ifndef NIGHT_SHARED_H
#define NIGHT_SHARED_H
#define TEXELS 88.0         /* building texels a metre */
#define TEX_U 128           /* one tile in memory */
#define TEX_V 64
#define TILE_U 126          /* the part of it that is its own */
#define TILE_V 62
#define SLOTS_U 8           /* tiles on the GPU: the screen and one more each way, wrapping */
#define SLOTS_V 27
#define GRID 3              /* quads a tile is drawn with, each way */
#define BLOCKS_U 14         /* small blocks of a tile, 9 x 7 or 8 texels: torches are drawn block by block */
#define BLOCKS_V 8
#define BLOCK_V(j) (31 * (j) / 4) /* first row of a block */
/* Torch light on painted colour is 1.09, .912, .563 and mist 1.25, 1.014, .61: this is their ratio, the greatest one 1. */
#define TORCH_R .9448
#define TORCH_G .9745
#define TORCH_B 1.
#define INK_R 12
#define INK_G 9
#define INK_B 20

#define RAYS 112            /* light rays across a beam */
#define RAY_SCALE 8191.0    /* packed ray lengths, per metre */
#define TORCHES 12
/* The mist of a torch hangs in level slices. */
#define SLICES 9
#define SLICE .216
#define FIRST .107
#define CURVE 1024          /* samples of the tone curves of mist and light, over 0 to MOST_MIST */
#define MOST_MIST 2.0
/* How a block of torch light is drawn, from cheap to dear, and the words of each one's record. See torch.c. */
#define FOG 0
#define FLAT 1
#define LIT 2
#define MIXED 3
#define NEAR 4
#define FOG_WORDS 5
#define FLAT_WORDS 7
#define LIT_WORDS 5
#define MIXED_WORDS 14
#define NEAR_WORDS 6
#define FLAT_AT 20480       /* where each kind starts, in words */
#define LIT_AT 49152
#define MIXED_AT 69632
#define NEAR_AT 169984
#define CELL_WORDS 212992
#define GRAIN (16. / 255.)

/* How the building is drawn: with a hit's colours, without, or in the lift's dark. */
#define CALM 1
#define HIT 2
#define RIDE 3

/* What a pixel of the actor picture shows: its alpha is this and 16 times the material. 1 to 12 are actors. */
#define GHOST 13            /* a guard seen through a wall */
#define THING 14            /* a door or the lift */
#define DROP 255            /* flying blood: the whole alpha. Any colour under it is the agent's, whom nothing tall hides */
#define TOP 17408.0         /* above every height, the lift's highest beam too */
#define KIT_COLORS 12       /* materials below this take the actor's own colours */
#define DROPS 1520          /* rain */
#define MOTES 68            /* dust in the air */
#endif
