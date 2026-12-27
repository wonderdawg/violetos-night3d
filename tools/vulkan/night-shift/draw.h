/* The reference's drawing order without its pixels: each step records what the GPU needs. Included at the end of the game's own code,
 * so names such as cx, zoom, people and bones are the game's. */
#include "view.h"
static View view;
static int place;
#define ADD(list, count, max) (view.count < max ? &view.list[view.count++] : &view.list[max - 1])

static void quad(Screen p, Screen u, Screen v, U c) {
  if (baking) return; /* bake.c draws the building */
  if (absf(u.x * v.y - u.y * v.x) < .005f || p.x + max(0, u.x) + max(0, v.x) < 0 || p.x + min(0, u.x) + min(0, v.x) > W ||
      p.y + max(0, u.y) + max(0, v.y) < 0 || p.y + min(0, u.y) + min(0, v.y) > ALL_ROWS) return;
  if (place != ALONE && drop > .001f) c = tone(c, 1 - drop);
  *ADD(quad, quads, MAX_QUADS) = (VQuad){p.x, p.y, (p.h + 4) * 2048, u.x, u.y, u.h * 2048, v.x, v.y, v.h * 2048, c & 0xffffff, place};
}
static Vec3 v3(Vec a) { return (Vec3){a.x, a.y, a.z}; }
static void upright(float x, float z, float low, float high, float wide, float deep) {
  *ADD(box, boxes, MAX_BOXES) = (VBox){base.x + AX.x * x + AZ.x * z, base.z + AX.z * x + AZ.z * z, low, high, AX.x * wide, AX.z * wide, AZ.x * deep, AZ.z * deep};
}
static void doorway(void) { upright(0, 0, 0, 2.148f, .848f, .06f); }
static void gate(float w) { /* the lift's landing: a lintel, and on each side a post with its sliding leaf */
  upright(0, 1.03f, 2.24f, 2.46f, 1.27f, .07f);
  for (int j = -1; j <= 1; j += 2) {
    upright(1.207f * j, 1.046f, 0, 2.32f, .058f, .0625f);
    if (w > .004f) upright((1.166f - w * .5f) * j, 1.02f, .02f, 2.2f, w * .5f, .055f);
  }
}
static void penumbra(V p, float y, float radius, float strength) {
  float w = radius * zoom;
  *ADD(shadow, shadows, MAX_SHADOWS) = (VShadow){px(p), py(p, y), w, w * EL, strength, who};
}
static void light(float x, float y, float size, float r, float g, float b, float hidden_above) {
  if (x + size > 0 && x - size < W && y + size > 0 && y - size < ALL_ROWS) *ADD(glow, glows, MAX_GLOWS) = (VGlow){x, y, size, r, g, b, hidden_above};
}
static void glow(float x, float y, float size, float r, float g, float b) { light(x, y, size, r, g, b, 1e6f); }
static VLight lamp(Beam b) { return (VLight){v3(b.from), v3(b.axis), b.gain, b.alarm, b.spread, b.range}; }

static void torch(Actor *g) {
  int caught = victim && g == people + victim, id = (int)(g - people);
  float loss = caught ? 1 - torchFade(action) : 0;
  Vec source = lampsAt[id], axis = poses[id].lampDir;
  V origin = flat(source), v = unit(flat(axis));
  if (!clear(g->p, origin, .0f, 1)) return;
  float far = max(.25f, reach() - dist(g->p, origin)) * (1 - .73f * loss);
  float alarm = caught ? alarmAt(action) : g->awake ? 1 : g->awareness * .7f;
  float power = (caught ? 1 : 1 + max(0, g->hit - .08f) * 9) * (1 - .96f * loss);
  lights[id] = (Beam){source, axis, power, alarm, coneSlope, far};
  V end = add(origin, mul(v, far));
  float extent = far * .41f + .25f, ux = px(origin), uy = py(origin, source.y), ex = px(end), ey = py(end, .57f);
  int l = max(0, min(ux - .33f * zoom, ex - extent * zoom)), r = min(W, max(ux + .33f * zoom, ex + extent * zoom));
  int t = max(0, min(uy - .2f * zoom, ey - (extent + .59f) * zoom)), b = min(ALL_ROWS, max(uy + .85f * zoom, ey + (extent + .56f) * zoom));
  if (l < r && t < b) *ADD(beam, beams, MAX_ACTORS) = (VBeam){lamp(lights[id]), origin.x, origin.z, v.x, v.z, l, t, r, b};
}

/* What a character carries, as three more joints. An unused one has no size. */
static void equip(Actor *g, int id, Performance *q, Vec ahead, Vec side, Vec up) {
  VActor *a = ADD(actor, actors, MAX_ACTORS);
  int player = !id, guard = g->kind == 1, attack = victim && player, held = victim && id == victim;
  Vec knuckle = vm(bones[12].y, -1), hand = off(bones[12].p, knuckle, .337f);
  Joint none = {hand, Q(0, 0, 0), Q(0, 0, 0), Q(0, 0, 0)}, tool = none, blade = none, extra = none;
  if (player) {
    Vec grip = off(hand, knuckle, .003f), point = norm(va(ahead, va(vm(AX, .142f), vm(up, -.78f + .57f * q->run))));
    if (attack) {
      float arc = keyAt(action).arc, draw = q->draw;
      float lateral = variation == RETURN ? -.92f + .81f * draw : -.86f + .67f * draw, along = .53f + .537f * draw - .624f * sn(PI * draw);
      point = norm(vmix(point, norm(va(vm(side, lateral), va(vm(ahead, along * cs(arc)), vm(up, sn(arc))))), q->hold));
    }
    Vec normal = norm(cross(point, up)), spine = cross(normal, point);
    tipAt = off(grip, point, .322f);
    tool = orient(grip, AX, point);
    blade = (Joint){grip, spine, point, normal};
    float edge = sat(.16f + under * .47f + keyPower * .5f);
    a->lit[0] = blend(tone(0x909496, edge), 0xffeed7, attack ? beatAccent(action) : 0);
    a->lit[1] = tone(0x617075, edge);
  } else if (guard) {
    tool = orient(off(hand, AY, .033f), AX, q->lampDir);
    if (!g->dead || (held && action < beat.contact + .082f)) extra = tool;
  } else extra = orient(hand, AX, AY);
  Joint all[BONES];
  memcpy(all, bones, sizeof bones);
  all[TOOL] = tool; all[BLADE] = blade; all[HELD] = extra;
  for (int i = 0; i < BONES; i++) a->bone[i] = (Bone){v3(all[i].p), v3(all[i].x), v3(all[i].y), v3(all[i].z)};
  memcpy(a->pigment, pigment, sizeof pigment);
  a->bounce = v3(bounceDir); a->lamp = v3(lampsAt[id]); a->at = v3(lift(g->p, 0));
  a->under = under; a->lantern = lantern; a->key = keyPower; a->red = flashRed;
  a->who = id; a->kind = g->kind; a->cutaway = occluded;
  a->near_count = 0;
  for (int i = 0; i < nearCount; i++)
    for (int j = 1; j < total; j++)
      if (j != id && nearLights[i].from.x == lights[j].from.x && nearLights[i].from.z == lights[j].from.z) { a->near[a->near_count++] = j; break; }
}

static void tracer(V a, float h, V b, float h2, float alpha) {
  float x = px(a), y = py(a, h);
  *ADD(tracer, tracers, MAX_TRACERS) = (VTracer){x, y, px(b), py(b, h2), alpha};
}
static void drawScene(void) {
  memset(lights, 0, sizeof lights);
  for (int i = total - 1; i >= 0; i--) perform(people + i, i);
  float age = .44f - hit;
  float impulse = .188f * ease(age, .094f, .019f) - .058f * interval(age, .052f, .113f, .128f, .208f) + .014f * interval(age, .179f, .226f, .232f, .322f);
  float ripple = shake * (1 - .925f * ease(hit, .163f, .272f));
  V push = mul(hitVector(), impulse);
  float jx = ripple * sn(clocktime * 75) + push.x, jy = ripple * sn(clocktime * 87) + push.z;
  viewKick = hit > 0 ? P(jx, jy) : P(0, 0);
  cx += jx; cy += jy;
  if (tapTime > 0) { tapX = px(aim); tapY = py(aim, 0); }
  view.cx = cx; view.cy = cy; view.zoom = zoom;
  view.foot_x = px(me.p); view.foot_y = py(me.p, 0);
  view.map_room = mark && drop < .999f && absf(px(P(4.91f, 4.47f)) - W * .5f) < W * .5f + zoom * 4;
  if (drop < .999f)
    for (int i = 1; i < total; i++) if ((!people[i].dead || (i == victim && action < beat.finish + .065f)) && people[i].kind == 1) torch(people + i);
  stride = W; rows = H; ox = W * .5f - cx * zoom; oy = H * .5f - cy * zoom; scale = zoom;
  if (drop < .999f) { place = SPILT; fragments(); view.spilt = view.quads; place = UPRIGHT; joinery(); }
  place = ALONE; shaft();
  selected = mode == RUN ? tracked : 0;
  selectionStrength = 1;
  if (mode == RUN && !selected && victim && selectedOnContact && contactAge < .225f) { selected = victim; selectionStrength = 1 - ease(contactAge, .07f, .225f); }
  for (int i = total - 1; i >= 0; i--) if (!i || drop < .66f) drawPerformer(people + i, i);
  if (drop < .6f) for (int i = 1; i < total; i++) {
    Actor *g = people + i;
    if (g->kind != 1 || (g->dead && i != victim) || absf(px(g->p) - W * .5f) > W * .5f + zoom || absf(py(g->p, 1) - H * .5f) > H * .5f + zoom) continue;
    Vec o = lampsAt[i];
    Screen p = project(o);
    if (p.x < 0 || p.x >= W || p.y < 0 || p.y >= ALL_ROWS) continue;
    float gain = lights[i].gain * (i == victim ? 1 - .43f * ease(action, beat.contact - .125f, beat.contact) : 1);
    float alarm = i == victim ? alarmAt(action) : g->awake ? 1 : g->awareness * .65f, above = (o.y + 4.066f) * 2048;
    light((int)p.x, (int)p.y, .87f * zoom, gain * 69, gain * (46 - alarm * 37), gain * (36 - alarm * 29), above);
    light((int)p.x, (int)p.y, .266f * zoom, gain * 171, gain * (125 - alarm * 92), gain * (103 - alarm * 71), above);
  }
  if (victim && beatAccent(action) > .001f) {
    float r = beatAccent(action);
    Screen p = project(tipAt);
    glow(p.x, p.y, .235f * zoom, r * 89, r * 103, r * 113);
  }
  if (hit > .327f) {
    float flare = ease(hit, .327f, .437f), spark = ease(hit, .399f, .433f);
    V origin = sub(me.p, mul(stagger, .104f));
    glow(px(origin), py(origin, 1.16f), zoom * .76f, flare * 130, flare * 48, flare * 30);
    glow(px(origin), py(origin, 1.16f), zoom * .36f, spark * 173, spark * 131, spark * 94);
  }
  if (victim && impact > 0 && hit < .34f) {
    V v = people[victim].p;
    float t = sat(impact / .061f);
    glow(px(v), py(v, 1.48f), .445f * zoom, 113 * t, 63 * t, 39 * t);
  }
  for (int i = 0; i < 8; i++) if (bullet[i].time > 0) {
    Trail b = bullet[i];
    float t = b.time / .108f;
    tracer(b.from, 1.34f, b.to, 1.01f, t);
    glow(px(b.from), py(b.from, 1.31f), zoom * 2, 180 * t, 111 * t, 53 * t);
  }
  view.dusty = drop < .4f;
  view.raining = view.dusty && !level;
  for (int i = 0; i < total; i++) view.light[i] = lamp(lights[i]);
  cx -= jx; cy -= jy;
}
static void grade(void) {
  view.lift = mode == PAUSE ? .27f : mode == WIN || mode == DOWN ? 1 - .75f * sm((timer - .32f) * 1.67f) : 1 - entry * entry * .76f;
  view.punch = victim && hit < .34f ? sat(impact * 17) : 0;
  view.flash = ease(hit, .358f, .429f);
  view.pressure = ease(hit, 0, .316f);
  view.blast = view.flash * .137f;
  V source = mul(hitVector(), -.257f * view.pressure);
  view.push_x = source.x; view.push_y = source.z;
  view.hit = hit;
}
static void tapRipples(void) {
  view.lead = view.echo = 0;
  if (tapTime <= 0 || mode != RUN || tracked) return;
  float age = TAP_TIME - tapTime, big = zoom / (42.6f * CAMERA_SCALE), a = sat(age / .46f), b = sat((age - .09f) / .46f);
  view.tap_x = tapX; view.tap_y = tapY;
  view.outer = big * (22 - 17 * sq(1 - a)); view.inner = big * (16 - 12 * sq(1 - b));
  view.lead = 1 - ease(age, .057f, .46f);
  view.echo = .88f * ease(age, .09f, .136f) * (1 - ease(age, .18f, TAP_TIME));
  view.width = (.88f - .32f * a) * big; view.thin = (.77f - .26f * b) * big;
}
/* Lettering cells are two phone pixels wide. Cells that touch become one rectangle. */
static void stamp(int x, int y, int w, int h, U c) {
  int l = max(0, x) * 2, t = ABOVE + max(0, y) * 2, r = min(x + w, W) * 2, b = ABOVE + min(y + h, H) * 2;
  if (l >= r || t >= b) return;
  VRect *last = view.rects ? &view.rect[view.rects - 1] : 0;
  if (last && last->color == c && last->y0 == t && last->y1 == b && last->x1 == l) last->x1 = r;
  else *ADD(rect, rects, MAX_RECTS) = (VRect){l, t, r, b, c};
}
const View *sim_view(void) {
  static int built = -1;
  int w = W, h = H;
  float z = zoom, l = lens, x = cx, y = cy;
  view.quads = view.spilt = view.actors = view.beams = view.shadows = view.glows = view.tracers = view.rects = view.boxes = 0;
  view.drop = drop;
  /* The game thinks in 360x764. The picture has twice that, and more above: a taller H puts its middle, and with it all that the camera
   * sees, as much lower. */
  W = w * 2; H = h * 2 + 2 * ABOVE; zoom = z * 2; lens = l * 2;
  drawScene(); grade(); tapRipples();
  W = w; H = h; zoom = z; lens = l;
  hud();
  /* Drawing nudges the camera by a rounding step. Never let that reach the rules. */
  cx = x; cy = y;
  view.mode = mode; view.level = level; view.clock = clocktime;
  view.selected = selected; view.arriving = arriving; view.strength = selectionStrength;
  view.span_x = spanX; view.span_z = spanZ; view.landing_x = cabinX[1];
  if (built != level) { /* walls never move */
    built = level;
    view.solids = 0;
    for (int i = 0; i < nr; i++) if (obs[i].solid) view.solid[view.solids++] = (VSolid){obs[i].l, obs[i].t, obs[i].r, obs[i].b};
  }
  view.leaves = countDoors;
  for (int i = 0; i < countDoors; i++) view.leaf[i] = (VLeaf){doors[i].pos.x, doors[i].pos.z, doors[i].move, doors[i].side};
  return &view;
}
#define X(v) h = fnv(h, &v, sizeof v)
static U fnv(U h, const void *p, unsigned n) { const uint8_t *a = p; while (n--) { h ^= *a++; h *= 0x01000193; } return h; }
/* The same bytes the reference's witness covers. */
uint32_t sim_hash(void) {
  U h = 0x811c9dc5;
  X(people); X(bits); X(doors); X(bullet); X(rng); X(cx); X(cy); X(panX); X(panY); X(goal); X(path); X(action); X(clocktime); X(timer); X(hit);
  X(impact); X(hush); X(stun); X(chapter); X(elapsed); X(aim); X(drop); X(openGate);
  return h;
}
