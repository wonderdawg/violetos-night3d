/* Runs the phone app itself on the Mac: the reference's sessions as touches on the phone's screen and clock. */
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#define SAVE "night-shift-save"
#define SPEAKER "night-shift-sound" /* a plain file takes the speaker's place */
#define ioctl(device, request, format) ((void)(format), 0)
#include "app.c"
#include "people.h"
#include "bake.h"
#include <time.h>
#undef ioctl
#define EXPECT(is) do { if (!(is)) { fprintf(stderr, "app: line %d: %s\n", __LINE__, #is); return 1; } } while (0)
static uint64_t now = 1000000;
static uint8_t picture[VG_W * VG_H * 4];
static int frames(int n) {
  while (n--) if (vg_app_frame(now += 16667) || vg_seal()) return fprintf(stderr, "app: %s\n", vg_problem()), 1;
  return 0;
}
static void touch(int type, float x, float y) { vg_app_event(&(VgEvent){.type = (uint16_t)type, .x = (int)(x * 2), .y = (int)(y * 2)}); }
static void tap(float x, float y) { touch(VG_TOUCH_DOWN, x, y); touch(VG_TOUCH_UP, x, y); }
static int kept(uint8_t out[6]) { /* the saved file */
  int fd = open(SAVE, O_RDONLY), n = fd < 0 ? 0 : (int)read(fd, out, 6);
  if (fd >= 0) close(fd);
  return n;
}
static int put(const char bytes[6]) {
  int fd = open(SAVE, O_CREAT | O_TRUNC | O_WRONLY, 0600), bad = write(fd, bytes, 6) != 6;
  return close(fd) || bad;
}
static long queued(void) { return lseek(speaker, 0, SEEK_CUR) / 2; }
static int play(const char *path, int until) {
  FILE *in = fopen(path, "r");
  int floor, total, next, type;
  float x, y;
  EXPECT(in && fscanf(in, "%d %d", &floor, &total) == 2 && fscanf(in, "%d %d %f %f", &next, &type, &x, &y) == 4);
  for (int f = 0; f < total && f < until; f++) {
    while (next == f) {
      if (type < 4) touch(type, x, y);
      else break; /* menus are tapped by the caller */
      if (fscanf(in, "%d %d %f %f", &next, &type, &x, &y) != 4) next = -1;
    }
    EXPECT(!frames(1));
  }
  fclose(in);
  return 0;
}
int app_test(const char *contract, const char *loss) {
  uint8_t file[6];
  enum { RESUME_ROW = 346, SOUND_ROW = 454, RETRY_ROW = 414, AGAIN_ROW = 508 };
  const int middle = VG_W / 4;
  unlink(SAVE);
  close(open(SPEAKER, O_CREAT | O_TRUNC | O_WRONLY, 0600));
  EXPECT(!vg_app_open() && status(S_MODE) == RUNNING && status(S_LEVEL) == 0);
  vg_app_focus(1);
  EXPECT(!frames(3) && !vg_submit(picture));
  touch(VG_TOUCH_DOWN, 100, -20); /* the system's bar */
  EXPECT(!frames(1) && !status(S_TAPPED));

  /* A whole floor, the lift, and the save it leaves. */
  EXPECT(!play(contract, 1400) && status(S_LEVEL) == 1 && status(S_MODE) == RUNNING);
  EXPECT(kept(file) == 6 && file[0] == 1 && file[2] == status(S_SAVED_KILLS) && file[4] + file[5] * 256 == status(S_SAVED_SECONDS));

  EXPECT(queued() >= 1340 * 800 && queued() <= 1340 * 800 + 2 * AHEAD); /* sound runs with the clock from the first touch, at frame 60 */

  /* Away and back: paused, nothing moves, then on again from the menu. */
  uint32_t before = sim_hash();
  vg_app_focus(0);
  EXPECT(status(S_MODE) == PAUSED);
  now += 60000000;
  vg_app_focus(1);
  EXPECT(!frames(2));
  EXPECT(status(S_MODE) == PAUSED);
  EXPECT(!vg_app_frame(now += 16667));
  for (int r = 0; r < VG_RANGES; r++) EXPECT(!vg_frame_dirty.count[r]); /* a still menu sends nothing */
  tap(middle, SOUND_ROW);
  EXPECT(!frames(1) && status(S_MUTE) && kept(file) == 6 && file[1] == 1);
  tap(middle, SOUND_ROW);
  EXPECT(!frames(1) && !status(S_MUTE) && status(S_MODE) == PAUSED);
  /* A save that cannot be written is not forgotten: it is written when the game is left. */
  EXPECT(!mkdir(SAVE ".new", 0700));
  tap(middle, SOUND_ROW);
  EXPECT(!frames(2) && status(S_MUTE) && kept(file) == 6 && file[1] == 0);
  EXPECT(!rmdir(SAVE ".new"));
  vg_app_focus(0);
  EXPECT(kept(file) == 6 && file[1] == 1);
  vg_app_focus(1);
  tap(middle, SOUND_ROW);
  EXPECT(!frames(1) && !status(S_MUTE) && status(S_MODE) == PAUSED && kept(file) == 6 && file[1] == 0);
  tap(middle, RESUME_ROW);
  EXPECT(!frames(1) && status(S_MODE) == RUNNING && sim_hash() != before);
  EXPECT(!frames(60));

  /* Closed and opened again: the same floor and totals. */
  int kills = status(S_SAVED_KILLS), seconds = status(S_SAVED_SECONDS);
  vg_app_close();
  EXPECT(!vg_app_open() && status(S_LEVEL) == 1 && status(S_SAVED_KILLS) == kills && status(S_SAVED_SECONDS) == seconds);
  vg_app_focus(1);

  /* A broken file starts a new game; a good one opens its floor. */
  EXPECT(!put("\77\0\0\0\0") && !vg_app_open() && status(S_LEVEL) == 0);
  EXPECT(!put("\3\0\7\2\54\1") && !vg_app_open() && status(S_LEVEL) == 3 && status(S_SAVED_KILLS) == 7 && status(S_SAVED_SECONDS) == 300);
  vg_app_focus(1);

  /* A new game from the pause menu of another floor: its first view was drawn while the menu stood there. */
  EXPECT(!frames(2));
  touch(VG_TOUCH_DOWN, 180, 300); touch(VG_TOUCH_UP, 180, 300);
  EXPECT(!frames(1));
  vg_app_focus(0);
  vg_app_focus(1);
  EXPECT(!frames(2) && status(S_MODE) == PAUSED && status(S_LEVEL) == 3);
  for (int i = 0; i < 500 && !bake_idle(); i++) usleep(10000);
  tap(middle, AGAIN_ROW);
  uint64_t start = clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID);
  EXPECT(!frames(1) && status(S_MODE) == RUNNING && status(S_LEVEL) == 0);
  printf("app: new game in %.1f ms\n", (double)(clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID) - start) * 1e-6);
  EXPECT(!put("\3\0\7\2\54\1") && !vg_app_open() && status(S_LEVEL) == 3);
  vg_app_focus(1);

  /* Hurt, down, and another try. */
  EXPECT(!play(loss, 760) && status(S_MODE) == LOST);
  tap(middle, RETRY_ROW);
  EXPECT(!frames(2) && status(S_MODE) == RUNNING && status(S_HP) == 3);
  vg_app_close();
  unlink(SAVE); unlink(SPEAKER);
  EXPECT(people_part[PARTS - 1].count <= MESH_POINTS);
  printf("app: touch, save, reload, mute, pause, resume, loss and restart work\n");
  return 0;
}
