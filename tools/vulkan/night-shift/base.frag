#version 450
/* The building by night. This covers the screen, so it stays short: everything smooth comes from tiles.vert. */
#include "frame.glsl"
#include "grain.glsl"
layout(constant_id = 0) const int STATE = CALM;
layout(binding = 1) uniform sampler2D night;
layout(binding = 2) uniform sampler2D paint;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec2 light; /* brightness, and what the agent's own light adds to it */
layout(location = 2) in vec2 grain_at;
layout(location = 3) in vec3 mul;
layout(location = 4) in vec3 add;
layout(location = 0) out vec4 color;
void main() {
  vec4 c = texture(night, uv);
  if (STATE == CALM) {
    float much = c.a * light.y + light.x, g = c.g * much;
    /* graded(), with one brightness for all three colours */
    float fleck = (texture(paper, grain_at).r * GRAIN - GRAIN * .5) * min(light.x, light.x * .416 + g * (.584 * 4.08)) - .75 / 255.;
    color = vec4(c.r * much + fleck, g + fleck, c.b * much + fleck, 1);
  } else if (STATE == HIT) {
    color = vec4(graded(c.rgb * (c.a * light.y + 1.), mul, add, grain_at), 1);
  } else {
    float line = 0.;
    if (f.foot.w != 0.) line = 1. - texture(paint, uv).a;
    else if (any(lessThan(textureGather(paint, uv, 3), vec4(1)))) { /* the colour under the lines: taken out of each texel, then filtered */
      vec2 at = uv * vec2(TEX_U, TEX_V * SLOTS_U * SLOTS_V) - .5, part = fract(at);
      c = vec4(0);
      for (int i = 0; i < 4; i++) {
        ivec2 to = ivec2(i & 1, i >> 1), texel = ivec2(floor(at)) + to;
        vec4 one = texelFetch(night, texel, 0);
        float ink = 1. - texelFetch(paint, texel, 0).a;
        if (ink > 0.) one = vec4(max(vec3(0), one.rgb - INK * ink) / (1. - ink), float(one.a > 0.));
        vec2 share = mix(1. - part, part, vec2(to));
        c += one * (share.x * share.y);
      }
    }
    c.rgb *= 1. + c.a * light.y;
    c.rgb = (c.rgb - INK * line * f.foot.w) * f.cam.w + INK * line * f.foot.w; /* lines do not fade before they go */
    color = vec4(graded(c.rgb, mul, add, grain_at), 1);
  }
}
