#version 450
/* Two-joint skinning and the reference's own lighting, at every corner. Colours are 0 to 255 here. */
#include "frame.glsl"
#include "actor.glsl"
layout(std430, binding = 8) readonly buffer Mesh { uint kit[32]; uint mesh[]; };
layout(location = 0) out vec3 paint;
layout(location = 1) out float h;
layout(location = 2) out vec2 at;          /* in the picture of heights */
layout(location = 3) flat out ivec4 what;  /* actor; 1 for cloth; what walls do: 0 hide them, 1 are cut away, 2 leave a trace; doors in front */
layout(location = 4) flat out float code;  /* the picture's alpha */
const vec3 EYE = vec3(SQ * EV, EL, SQ * EV);
float sat(float a) { return clamp(a, 0., 1.); }
float sq(float a) { return a * a; }
float sm(float a) { a = sat(a); return a * a * (3. - 2. * a); }
float band(float t, float a, float b) { return sm((t - a) / (b - a)); }
int low(uint a) { return int(a << 16) >> 16; }
int byte_of(uint a, int n) { return int(a << (24 - 8 * n)) >> 24; }
void joint(int who, uint bone, uvec2 w, uint z, out vec3 p, out vec3 n) {
  int i = int(bone) * 4;
  mat3 m = mat3(actor[who].bone[i + 1].xyz, actor[who].bone[i + 2].xyz, actor[who].bone[i + 3].xyz);
  p = actor[who].bone[i].xyz + m * (vec3(low(w.x), int(w.x) >> 16, low(w.y)) * .0001);
  n = m * (vec3(byte_of(w.y, 2), byte_of(w.y, 3), int(z << 24) >> 24) / 126.);
}
vec3 lit(int a, vec3 p, vec3 n, vec3 c, float gloss, float skin) {
  int id = actor[a].who.x;
  float under = actor[a].light.x, lantern = actor[a].light.y, key = actor[a].light.z;
  float facing = dot(n, EYE), away = 1. - sat(facing);
  float up = sat(.2 + n.y * .66 - n.x * .32 + n.z * .16), sculpt = sat(-.69 * n.x + .73 * n.y - .21 * n.z);
  float glint = under * gloss * sq(sq(sculpt)) * sat(.13 + n.y);
  float l = under * (.158 + .45 * up + .23 * sculpt) * (.568 + .432 * sat(p.y)) + under * skin * sat(.17 + .72 * facing + .11 * n.y);
  if (id == 1) {
    float tall = sat(p.y * .73);
    l += (.071 + .1 * sat(facing)) * (.78 + .22 * tall);
    glint += (21. + 29. * tall) * away * away * sat(.51 + .57 * n.y - .41 * n.x);
  }
  glint += sat(dot(n, actor[a].bounce.xyz)) * away * away * sat((p.y - 1.05) * 2.85) * (37. + gloss * 2.7);
  float reflected = 0., warning = 0.;
  if (lantern > 0.) {
    vec3 to = actor[a].lamp.xyz - p;
    float d2 = dot(to, to);
    reflected = lantern * (.036 + .236 * sat(dot(n, to) / sqrt(.036 + d2))) / (1. + d2 * 1.9);
  }
  for (int i = 0; i < actor[a].who.z; i++) {
    Light b = light[actor[a].near[i >> 3] >> (4 * (i & 7)) & 15u];
    vec3 to = p - b.from.xyz;
    float z = dot(to, b.axis.xyz), d2 = dot(to, to), radius = .18 + max(0., z) * b.more.x;
    float diff = sat(-dot(n, to) / sqrt(.04 + d2));
    float cone = sm(sat(1. - (d2 - z * z) / (radius * radius)) * 2.48) * sat(.48 + z * 2.7) * band(z, b.more.y + .28, b.more.y - .64);
    float power = b.from.w * cone * (1.29 - .091 * z), grazing = away * away;
    reflected += power * (.105 + .825 * diff + .207 * grazing) + b.from.w * .138 * diff / (.66 + d2);
    glint += power * gloss * (.49 * diff * diff + .72 * grazing);
    warning = max(warning, cone * b.axis.w);
  }
  float red = actor[a].light.w * (54. + 82. * up);
  reflected /= 1. + .156 * reflected;
  float tilt = sat(.38 + .48 * n.y - .345 * n.x + .21 * n.z), lamp = band(tilt, .441, .486);
  float hard = .182 + .351 * lamp + .342 * band(tilt, .729, .779) + .17 * band(tilt, .931, .96);
  float fill = id == 1 ? .675 + .281 * under : .612 + .451 * under;
  float bevel = sat((.44 - facing) * 3.5) * sat(.62 + n.y * .36 - .41 * n.x);
  float exposure = (.135 * l + hard * fill + .155 * under) * (.76 + .24 * sat(p.y));
  glint = glint * .611 + bevel * (id == 1 ? 41. : 59.);
  float warm = reflected + .22 * key * lamp + .155 * lantern * lamp, shade = (1. - lamp) * sat(under + .45);
  return c * (exposure * vec3(1.018 - .267 * shade, 1.004 - .169 * shade, 1.084) + warm * vec3(1.154, .963 - .693 * warning, .681 - .375 * warning)) +
         glint * vec3(1, .952, .932) + red * vec3(1, .171, .113) + shade * vec3(3, 6, 19) + vec3(0, 0, 6);
}
void main() {
  int a = gl_InstanceIndex, v = gl_VertexIndex * 6;
  uint extra = mesh[v + 4], kind = mesh[v + 5];
  vec3 p, n, p2, n2;
  joint(a, kind & 15u, uvec2(mesh[v], mesh[v + 1]), extra, p, n);
  uint part = extra >> 16 & 255u;
  if (part < 255u) {
    joint(a, kind >> 4 & 15u, uvec2(mesh[v + 2], mesh[v + 3]), extra >> 8, p2, n2);
    p = mix(p2, p, part / 255.); n = mix(n2, n, part / 255.);
  }
  uint material = kind >> 8, c = material < KIT_COLORS ? actor[a].pigment[material >> 2][material & 3u] : kit[material - KIT_COLORS];
  vec3 dye = floor(rgb(c) * 255. * (float(extra >> 24) / 154.) + .001);
  bool plain = material >= 10u, bright = material == 10u || material == 11u || (c & 0x8000000u) != 0u;
  float gloss = plain ? 6. : material == 2u ? 14. : material == 4u ? 22. : material == 1u ? 9. : 6.;
  paint = (bright ? dye : lit(a, p, n, dye, gloss, plain ? 0. : material == 1u ? .36 : material == 2u ? .034 : .031)) / 255.;
  ivec4 who = actor[a].who;
  int cloth = plain ? 0 : int(material) + 1;
  what = ivec4(a, cloth != 0 && cloth != 2, who.y == 0 ? 0 : who.x == 1 ? 1 : 2, who.w);
  code = float(who.x + 16 * cloth) / 255.;
  vec2 pixel = onto(p);
  at = pixel * f.wall.xy + f.wall.zw;
  h = (p.y + 4.) * 2048.;
  gl_Position = at_pixel(pixel, .5);
}
