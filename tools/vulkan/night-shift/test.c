/* Replays one recorded browser session and checks every frame of it.
 *   run app CONTRACT.txt LOSS.txt            the phone app instead (app_test.c)
 *   run SESSION.txt STATE OUT [FRAME...]     SESSION and STATE are the reference's own files
 * After every frame the whole state of the game must hash to the browser's value. The sound goes to OUT/sound.pcm, and the
 * listed frames to OUT/NNNNN.ppm. `every N FIRST LAST` in place of frames holds one in N. NIGHT_PACED=1 keeps to 60 frames a second,
 * so the building's workers get the time they have in play, and lists the slow frames. */
#include "regions.h"
#include "bake.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double ms(clockid_t clock) { struct timespec t; clock_gettime(clock, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }
#define MAIN ms(CLOCK_THREAD_CPUTIME_ID)
static int up(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static void spread(const char *name, float *v, int n) {
  float sum = 0;
  for (int i = 0; i < n; i++) sum += v[i];
  qsort(v, n, sizeof *v, up);
  printf("%s ms: mean %.3f p95 %.3f p99 %.3f max %.3f\n", name, sum / n, v[n * 95 / 100], v[n * 99 / 100], v[n - 1]);
}
static void save(const char *folder, int frame, const uint8_t *bgra) {
  char path[1024];
  snprintf(path, sizeof path, "%s/%05d.ppm", folder, frame);
  FILE *f = fopen(path, "wb");
  static uint8_t rgb[VG_W * VG_H * 3];
  for (int i = 0; i < VG_W * VG_H; i++) for (int k = 0; k < 3; k++) rgb[i * 3 + k] = bgra[i * 4 + 2 - k];
  fprintf(f, "P6\n%d %d\n255\n", VG_W, VG_H);
  fwrite(rgb, 3, VG_W * VG_H, f);
  fclose(f);
}
int app_test(const char *contract, const char *loss);
int main(int argc, char **argv) {
  if (argc == 4 && !strcmp(argv[1], "app")) return vg_open() || app_test(argv[2], argv[3]);
  if (argc < 4) return fprintf(stderr, "usage: run SESSION.txt STATE OUT [FRAME...]\n"), 2;
  FILE *in = fopen(argv[1], "r"), *state = fopen(argv[2], "r");
  char path[1024];
  snprintf(path, sizeof path, "%s/sound.pcm", argv[3]);
  FILE *sound = fopen(path, "wb");
  int floor, frames, next, type, bad = 0, every = argc > 7 && !strcmp(argv[4], "every") ? atoi(argv[5]) : 0;
  float x, y;
  if (!in || !state || !sound || fscanf(in, "%d %d", &floor, &frames) != 2) return fprintf(stderr, "cannot read the session\n"), 2;
  if (fscanf(in, "%d %d %f %f", &next, &type, &x, &y) != 4) next = -1;
  scene_everywhere = getenv("NIGHT_EVERYWHERE") != NULL;
  bake_plain = getenv("NIGHT_PLAIN") != NULL;
  int blind = getenv("NIGHT_BLIND") != NULL; /* the rules and the sound alone */
  int paced = getenv("NIGHT_PACED") != NULL;
  if (vg_open()) return 1;
  scene_open(2, 1); /* as on the phone */
  size(360, 764); density(1); boot(floor, 0);
  if (floor) restore(0, 0, 0);
  static uint8_t picture[VG_W * VG_H * 4];
  float *rules = malloc(4 * frames), *scene = malloc(4 * frames), *mix = malloc(4 * frames);
  uint64_t peak = 0, sum = 0, bytes = 0, most_bytes = 0;
  int draws = 0;
  double start = ms(CLOCK_MONOTONIC);
  for (int f = 0; f < frames; f++) {
    while (next == f) {
      if (type < 4) contact(type, x, y);
      else if (type == 4) togglePause();
      else { contact(3, 0, 0); pauseGame(); }
      if (fscanf(in, "%d %d %f %f", &next, &type, &x, &y) != 4) next = -1;
    }
    for (double early; paced && (early = start + f * 1000. / 60 - ms(CLOCK_MONOTONIC)) > 0;) usleep((useconds_t)(early * 1000) + 1);
    double t = MAIN;
    advance(f ? 0.016666666984558105f : .016f);
    double t1 = MAIN;
    if (!blind) scene_frame(sim_view());
    double t2 = MAIN;
    fwrite(audio(800, 48000), 2, 800, sound);
    if (paced && t2 - t > 2) printf("frame %d: %.1f ms, floor %d\n", f + 1, t2 - t, status(S_LEVEL));
    mix[f] = MAIN - t2; scene[f] = t2 - t1; rules[f] = t1 - t;
    uint32_t want;
    if (fscanf(state, "%x %*f %*f %*d %*d", &want) != 1 || want != sim_hash()) if (bad++ < 3) fprintf(stderr, "frame %d: state differs\n", f + 1);
    if (blind) continue;
    const VgDraw *d = vg_range(VG_DRAW);
    uint64_t work = 0, sent = 0;
    int used = 0;
    for (int i = 0; i < VG_DRAWS; i++) { work += (uint64_t)d[i].count * d[i].instances; used += d[i].count > 3; }
    for (int r = 0; r < VG_RANGES; r++) for (unsigned i = 0; i < vg_frame_dirty.count[r]; i++) sent += vg_frame_dirty.span[r][i].end - vg_frame_dirty.span[r][i].offset;
    sum += work; bytes += sent;
    if (work > peak) peak = work;
    if (f && sent > most_bytes) most_bytes = sent;
    if (used > draws) draws = used;
    int held = every && (f + 1 - atoi(argv[6])) % every == 0 && f + 1 >= atoi(argv[6]) && f + 1 <= atoi(argv[7]);
    for (int i = 4; i < argc && !every; i++) held |= atoi(argv[i]) == f + 1;
    if (vg_seal() || (held && vg_submit(picture))) return fprintf(stderr, "frame %d: %s\n", f + 1, vg_problem()), 1;
    if (held) save(argv[3], f + 1, picture);
  }
  fclose(sound);
  printf("%d frames, state differs in %d\n", frames, bad);
  spread("rules", rules, frames); spread("scene", scene, frames); spread("sound", mix, frames);
  printf("vertices drawn: mean %llu most %llu; draws %d; bytes sent: mean %llu most %llu\n", (unsigned long long)(sum / frames), (unsigned long long)peak, draws,
         (unsigned long long)(bytes / frames), (unsigned long long)most_bytes);
  return bad && !blind; /* the reference drew while it recorded its states */
}
