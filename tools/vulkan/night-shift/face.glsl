/* The building behind any pixel. */
layout(binding = 2) uniform sampler2D paints;
layout(binding = 12) uniform usampler2D heights;
ivec2 texel(vec2 pixel) {
  const vec2 size = vec2(TILE_U, TILE_V);
  vec2 t = floor(pixel * f.map.x + f.map.yz), tile = floor((t + .5) / size);
  ivec2 slot = ivec2(tile) - f.slots.xy;
  slot -= ivec2(greaterThanEqual(slot, ivec2(SLOTS_U, SLOTS_V))) * ivec2(SLOTS_U, SLOTS_V);
  return ivec2(t - tile * size) + 1 + ivec2(0, TEX_V * (slot.x + slot.y * SLOTS_U));
}
float height(vec2 pixel) { return float(texture(heights, pixel * f.wall.xy + f.wall.zw).r); }
/* Painted colour as torch light shows it; alpha: 1 less the strength of an ink line. */
vec4 painted(vec2 pixel) { return texelFetch(paints, texel(pixel), 0); }
/* Who a pixel of the actor picture shows. */
int whose(vec4 person) {
  int code = int(person.a * 255. + .5);
  return code == DROP ? person.b > 0. ? 1 : THING : code & 15;
}
/* The actor picture's depth, in three bands: a door, 1/4; what a guard is seen through, 1/4; an actor, drop or the lift, 1/2.
 * Gives the height of the surface there: `behind` is the building's, for where nothing was drawn. */
float surface(float z, float behind) {
  return z >= .5 ? (z - .5) * 2. * TOP : z >= .25 ? (z - .25) * 4. * TOP : z > 0. ? z * 4. * TOP : behind * f.map.w;
}
