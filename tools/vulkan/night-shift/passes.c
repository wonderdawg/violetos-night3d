/* The recorded frame: a picture of the actors, then everything on the target in the reference's own order. */
#include "regions.h"
#include "vg_vulkan.h"
#include "actor_frag.h"
#include "actor_vert.h"
#include "air_frag.h"
#include "air_vert.h"
#include "base_frag.h"
#include "cast_frag.h"
#include "discs_vert.h"
#include "feet_frag.h"
#include "glare_frag.h"
#include "glow_frag.h"
#include "ink_frag.h"
#include "limit_frag.h"
#include "quads_frag.h"
#include "quads_vert.h"
#include "rects_vert.h"
#include "ring_frag.h"
#include "room_frag.h"
#include "shadow_frag.h"
#include "things_frag.h"
#include "tiles_vert.h"
#include "torch_frag.h"
#include "torch_vert.h"
#include "words_frag.h"
#include <stdio.h>
#include <stdlib.h>

enum { COLOR = VK_FORMAT_R8G8B8A8_UNORM, DEPTH = VK_FORMAT_D16_UNORM, FINAL = VK_FORMAT_B8G8R8A8_UNORM };
static VkImage actors, depths;
static VkImageView actorsV, depthsV, orderV;
static VkPipelineLayout layout;
static VkDescriptorSet set;
static VkPipeline actor, things, drops, tiles, hit, ride, room, torch[5], limit, quads, shadows, feet, cast, glows, glare, rain, dust, ink, ring, words;
enum { AWAY = -1, LEAST = -2, DROPPED = -3 }; /* for the actor picture; the darker of two; the actor picture, keeping colours and the greater alpha; anything else is a blend on the target */
/* `nearest` keeps the highest surface; `choice` is the vertex shader's constant. */
static VkPipeline make(VkShaderModule v, VkShaderModule f, int blend, int nearest, int choice) {
  static const VkSpecializationMapEntry entry = {0, 0, 4};
  const VkSpecializationInfo info = {1, &entry, 4, &choice};
  VgPipeline p = {.vertex = v, .fragment = f, .layout = layout, .color = blend == AWAY || blend == DROPPED ? COLOR : FINAL, .depth = DEPTH, .blend = blend == AWAY ? VG_REPLACE : blend < AWAY ? VG_CUSTOM : blend,
                  .depth_test = nearest, .depth_write = nearest, .compare = blend == AWAY || blend == DROPPED ? VK_COMPARE_OP_GREATER : VK_COMPARE_OP_GREATER_OR_EQUAL, .constants = choice ? &info : NULL};
  if (blend == AWAY && !choice) p.cull = VK_CULL_MODE_FRONT_BIT; /* the far side of people */
  p.custom = (VkPipelineColorBlendAttachmentState){VK_TRUE, VK_BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_ADD, 15};
  if (blend == LEAST) p.custom.colorBlendOp = p.custom.alphaBlendOp = VK_BLEND_OP_MIN;
  if (blend == DROPPED) p.custom.colorBlendOp = p.custom.alphaBlendOp = VK_BLEND_OP_MAX;
  return vg_pipeline(&p);
}
void vg_setup(void) {
  actors = vg_private_image(VG_W, VG_H, COLOR, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, &actorsV);
  depths = vg_private_image(VG_W, VG_H, DEPTH, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, &depthsV);
  vg_private_image(VG_W, VG_H, DEPTH, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, &orderV); /* lives in tile memory only */
  VkSampler near = vg_sampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE), around = vg_sampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT), soft = vg_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
  const VkShaderStageFlags V = VK_SHADER_STAGE_VERTEX_BIT, P = VK_SHADER_STAGE_FRAGMENT_BIT;
  const VkDescriptorType image = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, data = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  const VkImageLayout read = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, arena = VK_IMAGE_LAYOUT_GENERAL;
#define PART(r) VG_ARENA_RANGE, vg_regions[r].offset, vg_regions[r].bytes, 0, 0, 0
  VgBinding b[] = {
      {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, V | P, PART(R_FRAME)}, {1, image, P, 0, 0, 0, vg_region_view(R_NIGHT), soft, arena}, {2, image, P, 0, 0, 0, vg_region_view(R_PAINT), near, arena},
      {3, image, P, 0, 0, 0, vg_region_view(R_PAPER), near, arena}, {4, data, V, PART(R_QUADS)}, {5, data, V, PART(R_RECTS)}, {6, data, V | P, PART(R_ACTORS)}, {7, data, V, PART(R_BEAMS)},
      {8, data, V, PART(R_MESH)}, {9, data, V, PART(R_DISCS)}, {10, image, P, 0, 0, 0, actorsV, near, read}, {11, image, V | P, 0, 0, 0, depthsV, near, read},
      {12, image, V | P, 0, 0, 0, vg_region_view(R_HEIGHTS), around, arena}, {13, image, P, 0, 0, 0, vg_region_view(R_CURVE), soft, arena}, {14, image, P, 0, 0, 0, vg_region_view(R_RAYS), near, arena}, {15, data, V, PART(R_CELLS)}};
  VkDescriptorSetLayout sl;
  set = vg_set(b, 16, &sl);
  layout = vg_layout(&sl, 1, 0, 0);
  VkShaderModule quad = VG_SHADER(quads_vert), rect = VG_SHADER(rects_vert), disc = VG_SHADER(discs_vert), air = VG_SHADER(air_vert), thin = VG_SHADER(air_frag);
  actor = make(VG_SHADER(actor_vert), VG_SHADER(actor_frag), AWAY, 1, 0);
  VkShaderModule thing = VG_SHADER(things_frag);
  things = make(quad, thing, AWAY, 1, 1);
  drops = make(quad, thing, DROPPED, 1, 1);
  VkShaderModule tile = VG_SHADER(tiles_vert), base = VG_SHADER(base_frag), light = VG_SHADER(torch_vert), lit = VG_SHADER(torch_frag);
  tiles = make(tile, base, VG_REPLACE, 0, CALM);
  hit = make(tile, base, VG_REPLACE, 0, HIT);
  ride = make(tile, base, VG_REPLACE, 0, RIDE);
  room = make(rect, VG_SHADER(room_frag), VG_ADD, 0, 0);
  for (int kind = FOG; kind <= NEAR; kind++) torch[kind] = make(light, lit, VG_PREMULTIPLIED, 0, kind);
  limit = make(rect, VG_SHADER(limit_frag), LEAST, 0, 0);
  quads = make(quad, VG_SHADER(quads_frag), VG_ALPHA, 1, 0);
  shadows = make(disc, VG_SHADER(shadow_frag), VG_PREMULTIPLIED, 0, 0);
  feet = make(disc, VG_SHADER(feet_frag), VG_PREMULTIPLIED, 0, 0);
  cast = make(rect, VG_SHADER(cast_frag), VG_ALPHA, 0, 0);
  glows = make(disc, VG_SHADER(glow_frag), VG_ADD, 0, 1);
  glare = make(disc, VG_SHADER(glare_frag), LEAST, 0, 2);
  rain = make(air, thin, VG_ALPHA, 0, 0);
  dust = make(air, thin, VG_CUSTOM, 0, 0);
  ink = make(rect, VG_SHADER(ink_frag), VG_PREMULTIPLIED, 0, 0);
  ring = make(disc, VG_SHADER(ring_frag), VG_ALPHA, 0, 0);
  words = make(rect, VG_SHADER(words_frag), VG_REPLACE, 0, 0);
}
static VkPipeline bound;
static void draw(VkCommandBuffer c, VkPipeline p, int slot) {
  if (p != bound) vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, bound = p);
  vg_draw(c, (unsigned)slot);
}
static void figures(VkCommandBuffer c) {
  const VkPipelineStageFlags out = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, read = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                             tests = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
  const VkImageLayout none = VK_IMAGE_LAYOUT_UNDEFINED, shown = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, color = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, depth = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
  vg_image_barrier(c, actors, VK_IMAGE_ASPECT_COLOR_BIT, none, color, read, 0, out, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
  vg_image_barrier(c, depths, VK_IMAGE_ASPECT_DEPTH_BIT, none, depth, read, 0, tests, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
  /* Both stay: outlines need every neighbour's owner and height. */
  VkRenderingAttachmentInfo ca = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = actorsV, .imageLayout = color, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
  VkRenderingAttachmentInfo da = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = depthsV, .imageLayout = depth, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
  vkCmdBeginRendering(c, &(VkRenderingInfo){.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {VG_W, VG_H}}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &ca, .pDepthAttachment = &da});
  draw(c, actor, D_AGENT);
  draw(c, actor, D_BLADE);
  draw(c, drops, D_DROPS);
  draw(c, actor, D_GUARDS);
  draw(c, actor, D_SUITS);
  draw(c, actor, D_KNIFE);
  draw(c, actor, D_CASE);
  draw(c, things, D_THINGS);
  vg_end(c);
  vg_image_barrier(c, actors, VK_IMAGE_ASPECT_COLOR_BIT, color, shown, out, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, read, VK_ACCESS_SHADER_READ_BIT);
  vg_image_barrier(c, depths, VK_IMAGE_ASPECT_DEPTH_BIT, depth, shown, tests, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, read, VK_ACCESS_SHADER_READ_BIT);
}
static void picture(VkCommandBuffer c) {
  const float zero = 0;
  vg_begin(c, vg.target, orderV, VG_W, VG_H, (const float[4]){0, 0, 0, 1}, &zero);
  draw(c, tiles, D_TILES);
  draw(c, hit, D_HIT);
  draw(c, ride, D_RIDE);
  draw(c, room, D_ROOM);
  for (int kind = FOG; kind <= NEAR; kind++) draw(c, torch[kind], D_FOG + kind);
  draw(c, limit, D_LIMIT);
  draw(c, quads, D_BLOOD);
  draw(c, shadows, D_SHADOWS);
  draw(c, quads, D_QUADS);
  draw(c, cast, D_CAST);
  draw(c, feet, D_FEET);
  draw(c, glows, D_GLOWS);
  draw(c, glare, D_GLARE);
  draw(c, rain, D_RAIN);
  draw(c, dust, D_DUST);
  draw(c, ink, D_INK);
  draw(c, ring, D_RING);
  draw(c, words, D_WORDS);
  vg_end(c);
}
static void sure(int fine) { if (!fine) { fprintf(stderr, "night-shift: cannot record\n"); exit(1); } }
/* The phone takes command buffers of at most 16 KiB, so each part has its own, recorded once.
 * Family 0 is the graphics queue of both drivers. */
void vg_commands(VkCommandBuffer c) {
  extern PFN_vkVoidFunction vg_instance_proc(const char *);
  static void (*const parts[])(VkCommandBuffer) = {figures, picture};
  enum { PARTS = sizeof parts / sizeof *parts };
  PFN_vkCmdExecuteCommands execute = (PFN_vkCmdExecuteCommands)vg_instance_proc("vkCmdExecuteCommands");
  VkCommandPool pool;
  VkCommandBuffer made[PARTS];
  sure(execute != 0);
  sure(!vkCreateCommandPool(vg.device, &(VkCommandPoolCreateInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}, NULL, &pool));
  sure(!vkAllocateCommandBuffers(vg.device, &(VkCommandBufferAllocateInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_SECONDARY, .commandBufferCount = PARTS}, made));
  VkCommandBufferInheritanceInfo alone = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO};
  for (unsigned i = 0; i < PARTS; i++) {
    sure(!vkBeginCommandBuffer(made[i], &(VkCommandBufferBeginInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .pInheritanceInfo = &alone}));
    vkCmdBindDescriptorSets(made[i], VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 0, NULL);
    vkCmdBindIndexBuffer(made[i], vg.buffers[VG_INDEX], 0, VK_INDEX_TYPE_UINT16);
    bound = VK_NULL_HANDLE;
    parts[i](made[i]);
    sure(!vkEndCommandBuffer(made[i]));
  }
  execute(c, PARTS, made);
}
