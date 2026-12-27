#version 450
/* Rain, dust and shots: thin lines and single pixels, placed from the clock alone. */
#include "frame.glsl"
layout(std430, binding = 9) readonly buffer Discs { vec4 disc[]; };
layout(location = 0) flat out vec4 paint;
uint hash(uint h) { h = (h ^ h >> 16) * 0x7feb352du; h = (h ^ h >> 15) * 0x846ca68bu; return h ^ h >> 16; }
float sn(float a) {
  a = mod(a + 3.14159265, 6.2831853) - 3.14159265;
  float b = 1.27323954 * a - .405284735 * a * abs(a);
  return b * (.775 + .225 * abs(b));
}
void main() {
  int i = gl_VertexIndex >> 2, side = gl_VertexIndex & 1, end = gl_VertexIndex >> 1 & 1;
  float clock = f.extra.y;
  vec2 p;
  vec3 mul, add;
  bool dust = false;
  if (i < DROPS) {
    uint h = hash(uint(i + 41)), n = hash(uint(1733 + i));
    vec3 at = vec3(float(h % 42000u) * .001 - 7.2, 0, float(n % 42000u) * .001 - 9.5);
    float d = fract(clock * 1.89 + float(h >> 16) * .0001);
    at += vec3(.85 * d, 5.9 - 7.1 * d, .23 * d);
    bool gone = abs(onto(vec3(at.x, 0, at.z)).x - 360.) >= 360.;
    if (end == 1) at += vec3(.042, -.157 - float(n % 22u) * .008, .013);
    p = floor(onto(at)) + vec2(side, end);
    paint = vec4(171, 184, 223, 0) / 255.;
    paint.a = .056 + float(n % 10u) * .014;
    if (gone) p = vec2(-9);
  } else if (i < DROPS + MOTES) {
    i -= DROPS;
    dust = true;
    float a = clock + i * 451.54;
    vec2 at = vec2(float(hash(uint(234 + i)) % 1000u), float(hash(uint(i)) % 1000u)) * .001 * f.extra.zw + vec2(.61 * sn(.7 * a), .42 * sn(.95 * a));
    p = floor(onto(vec3(at.x, 1.24 + sn(a * .57) * .59, at.y))) + vec2(side, end);
    paint = vec4(.3, .28, .25, 0); /* times what is there: dust shows only in the light */
  } else {
    vec4 d = disc[2 * (i - DROPS - MOTES)];
    vec2 way = d.zw - d.xy, across = vec2(-way.y, way.x) / max(.01, length(way));
    p = (end == 1 ? d.zw : d.xy) + across * (side - .5);
    paint = vec4(1, 218. / 255., 155. / 255., disc[2 * (i - DROPS - MOTES) + 1].x);
  }
  grade_at(p, mul, add);
  if (!dust) paint.rgb = paint.rgb * mul + add;
  gl_Position = at_pixel(p, 0);
}
