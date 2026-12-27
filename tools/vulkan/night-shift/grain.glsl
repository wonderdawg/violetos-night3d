/* Paper grain, fixed to the screen. Dark ink takes less of it. The reference drops fractions at every step: three quarters of a level in all. */
layout(binding = 3) uniform sampler2D paper;
vec3 graded(vec3 c, vec3 mul, vec3 add, vec2 at) { /* at: 0 to 1 over the screen */
  float grain = texture(paper, at).r * GRAIN - GRAIN * .5;
  return c * mul + add - .75 / 255. + grain * (.416 + .584 * min(1., c.g * 4.08)) * mul.y;
}
