#version 450
/* Torch light on the building, and mist between it and the eye. Most of it is even enough to come from a block's corners; only
 * shadow edges, uneven surfaces and the air around the lamp are worked out here, to the pixel. */
#include "frame.glsl"
#include "torch.glsl"
layout(binding = 1) uniform sampler2D night;
layout(binding = 2) uniform sampler2D paint;
layout(binding = 3) uniform sampler2D paper;
layout(binding = 12) uniform usampler2D heights;
layout(binding = 13) uniform sampler2D curve; /* the reference's two steps of tone: x for mist, y for light on a surface */
layout(binding = 14) uniform sampler2D rays;
layout(location = 0) out vec4 color;
float sm(float a) { a = clamp(a, 0., 1.); return a * a * (3. - 2. * a); }
float ray_at(float q) { return texture(rays, vec2(q * (RAYS * .5 / (RAYS + 1)) + (RAYS * .5 / (RAYS + 1)), (float(what.x) + .5) / TORCHES)).r * (65535. / RAY_SCALE); }
float seen(float up) { /* 1 where the slice of mist at this height is lit */
  vec2 s = along.xy + rise.xy * up;
  return s.x >= 0. && s.x <= ray_at(s.y / (cone.z * s.x + .081)) ? 1. : 0.;
}
float density(vec2 s, float up) {
  float rest = (up - cone.x - s.x * cone.y) / (.16 + s.x * .271), across = s.y / (cone.z * s.x + .081);
  return max(0., 1. - rest * rest - across * across) * clamp((cone.w - s.x) * 1.4, 0., 1.) * (1.183 - s.x * .15 + 1.14 / (1. + s.x * 4.7));
}
float bounce(float y) { /* light on a surface at this height */
  vec2 p = along.xy + rise.xy * y;
  float far = cone.w, q = p.y / (cone.z * p.x + .055);
  float b = sm(6.5 - 6.5 * abs(q)) * sm(far * 1.58 + .0395 - p.x * 1.58) * (.93 - .45 * q * q) * clamp(p.x * .49 + y * .71 - .0588, 0., 1.) * clamp(3.484 - y * 1.34, 0., 1.);
  if (KIND == LIT || (what.z & 2) == 0) return b;
  float d = ray_at(q);
  if (y <= -.1 || p.x <= .017 || p.x >= min(far, d + (y > .21 ? .12 : 0.)) + .14) return 0.;
  if (y > .24 && d < far - .1) b *= sm((d + .259 - p.x) / .191) * (1. + .69 * sm((p.x - d + .37) / .19));
  return b;
}
void main() {
  vec2 m = mist_light;
  if (KIND >= LIT) {
    float y = float(texture(heights, along.zw).r) * (1. / 2048.) - 4.;
    if (KIND == MIXED) {
      vec4 see = clamp((level - y) * 1e5 + 1., 0., 1.);
      if (what.y > 0) {
        see.x *= seen(level.x);
        if (what.y > 1) {
          see.y *= seen(level.y);
          if (what.y > 2) { see.z *= seen(level.z); if (what.y > 3) see.w *= seen(level.w); }
        }
      }
      m.x += dot(terms, see);
    }
    if (KIND == NEAR) for (int left = what.w & 0x1ff << int(clamp(ceil((y - FIRST) / SLICE), 0., 9.)); left != 0; left &= left - 1) {
      float up = FIRST + SLICE * findLSB(left);
      m.x += density(along.xy + rise.xy * up, up) * seen(up) * (.157 / MOST_MIST);
    }
    if (KIND == LIT || what.z != 0) m.y = bounce(y) * (1. / MOST_MIST);
  }
  float mist = texture(curve, vec2(m.x, .5)).x, sheet = 0.;
  vec3 light = vec3(mist);
  vec4 dye;
  if (KIND != FOG) {
    sheet = texture(curve, vec2(m.y, .5)).y;
    dye = texture(paint, uv);
    light = dye.rgb * (sheet * (.59715 * 255. / 122.)) + (mist + sheet * (54. / 122.));
    light.r += rise.z * sheet;
  }
  light *= tint.rgb;
  float veil = min(.36, (mist + sheet) * .252);
  if (KIND != FOG && (light.r > .6 * tint.w || f.plain.x == 0.)) { /* near full brightness, where the reference stops before it darkens the picture's edges; or a hit's tint */
    vec3 mul = tint.w * f.plain.yzw, add = grain_at.z * (vec3(149, -24, -22) / 255.); /* as in grade_at() */
    add.r += tint.w * (4. / 255.) * f.tone.y;
    vec4 c = texture(night, uv); /* what the light is added to, as in base.frag */
    vec2 near = (gl_FragCoord.xy - .5 - f.foot.xy) * f.foot.z * vec2(1, 1.18743);
    c.rgb *= (1. + c.a * (.33197 / (1. + dot(near, near)) - .34229)) * (1. - veil);
    light = min(light, (1. - c.rgb) * mul) + add * veil + min(vec3(0), c.rgb * mul + add);
  }
  light += (texture(paper, grain_at.xy).r * GRAIN - GRAIN * .5) * .584 * min(tint.w, light.g * 4.08);
  if (KIND > FLAT) light = mix(INK * (tint.w * veil), light, dye.a); /* lines stay as dark as they were */
  color = vec4(light, veil);
}
