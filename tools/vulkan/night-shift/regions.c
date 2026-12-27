#include "regions.h"
#define PAGES(bytes) (((bytes) + 4095) & ~4095)
enum { TILE_BYTES = TEX_U * TEX_V * 4 * SLOTS_U * SLOTS_V, HEIGHT_BYTES = 2048 * TILE_V * SLOTS_V,
       NIGHT_AT = 4096, PAINT_AT = NIGHT_AT + PAGES(TILE_BYTES), HEIGHTS_AT = PAINT_AT + PAGES(TILE_BYTES), PAPER_AT = HEIGHTS_AT + PAGES(HEIGHT_BYTES), QUADS_AT = PAPER_AT + PAGES(768 * VG_H),
       RECTS_AT = QUADS_AT + PAGES(MAX_QUADS * sizeof(VQuad)), ACTORS_AT = RECTS_AT + PAGES(RECTS * sizeof(VRect)), BEAMS_AT = ACTORS_AT + PAGES(sizeof(People)),
       RAYS_AT = BEAMS_AT + PAGES(TORCHES * sizeof(Beam)), CELLS_AT = RAYS_AT + PAGES(256 * TORCHES), CURVE_AT = CELLS_AT + PAGES(CELL_WORDS * 4), MESH_AT = CURVE_AT + PAGES(CURVE * 4), DISCS_AT = MESH_AT + PAGES(128 + MESH_POINTS * 24) };
const VgRegion vg_regions[] = {
    [R_FRAME] = {"frame", VG_UNIFORMS, 0, 4096, 0, 0, 0},
    [R_NIGHT] = {"night", VG_IMAGE, NIGHT_AT, TILE_BYTES, TEX_U, TEX_V * SLOTS_U * SLOTS_V, VK_FORMAT_R8G8B8A8_UNORM},
    [R_PAINT] = {"paint", VG_IMAGE, PAINT_AT, TILE_BYTES, TEX_U, TEX_V * SLOTS_U * SLOTS_V, VK_FORMAT_R8G8B8A8_UNORM},
    [R_HEIGHTS] = {"heights", VG_IMAGE, HEIGHTS_AT, HEIGHT_BYTES, TILE_U * SLOTS_U, TILE_V * SLOTS_V, VK_FORMAT_R16_UINT},
    [R_PAPER] = {"paper", VG_IMAGE, PAPER_AT, PAGES(768 * VG_H), VG_W, VG_H, VK_FORMAT_R8_UNORM},
    [R_QUADS] = {"quads", VG_STORAGE, QUADS_AT, MAX_QUADS * sizeof(VQuad), 0, 0, 0},
    [R_RECTS] = {"rects", VG_STORAGE, RECTS_AT, RECTS * sizeof(VRect), 0, 0, 0},
    [R_ACTORS] = {"actors", VG_STORAGE, ACTORS_AT, sizeof(People), 0, 0, 0},
    [R_BEAMS] = {"beams", VG_STORAGE, BEAMS_AT, TORCHES * sizeof(Beam), 0, 0, 0},
    [R_RAYS] = {"rays", VG_IMAGE, RAYS_AT, 256 * TORCHES, RAYS + 1, TORCHES, VK_FORMAT_R16_UNORM},
    [R_CELLS] = {"cells", VG_STORAGE, CELLS_AT, CELL_WORDS * 4, 0, 0, 0},
    [R_CURVE] = {"curve", VG_IMAGE, CURVE_AT, CURVE * 4, CURVE, 1, VK_FORMAT_R16G16_SFLOAT},
    [R_MESH] = {"mesh", VG_STORAGE, MESH_AT, 128 + MESH_POINTS * 24, 0, 0, 0},
    [R_DISCS] = {"discs", VG_STORAGE, DISCS_AT, DISCS * 32, 0, 0, 0},
};
const unsigned vg_region_count = sizeof vg_regions / sizeof *vg_regions;
