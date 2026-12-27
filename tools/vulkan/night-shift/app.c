/* Night Shift on the phone: touch, clock, sound and the saved floor. */
#include "../game-kit/vg_app.h"
#include "regions.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#ifdef NIGHT_DEMO /* plays the reference's hard session, one step a frame, for timing: no saves */
#include "demo.h"
#define SAVE "/data/none/demo"
#endif
#ifndef SAVE /* must be /data/<installed app name> or /data/<name>.*: the system hides every other path */
#define SAVE "/data/night3d" /* the shipped 1.0.0 file: floor, muted, kills, alarms, seconds low, seconds high */
#endif
#ifndef SPEAKER
#define SPEAKER "/dev/violet/audio"
#endif
enum { RATE = 48000, AHEAD = RATE * 45 / 1000, BLOCK = 2048, AUDIO_CONFIG = 0x5610, FLOORS = 5, BAKERS = 2 };
static uint64_t last, heard_from, sent;
static int speaker = -1, sounding, touched = 1;
static uint8_t tried[6], saved[6];

/* The old file stays whole until the new one is. One that could not be written is tried again when the game is left, not every frame. */
static void save(int again) {
  int seconds = status(S_SAVED_SECONDS);
  const uint8_t now[6] = {(uint8_t)(status(S_MODE) == WON ? 0 : status(S_LEVEL)), (uint8_t)(status(S_MUTE) | (saved[1] & 2)), (uint8_t)status(S_SAVED_KILLS),
                          (uint8_t)status(S_SAVED_ALARMS), (uint8_t)seconds, (uint8_t)(seconds >> 8)};
  if (!memcmp(now, saved, sizeof now) || (!again && !memcmp(now, tried, sizeof now))) return;
  memcpy(tried, now, sizeof now);
  int fd = open(SAVE ".new", O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0) return;
  int bad = write(fd, now, sizeof now) != sizeof now;
  bad |= close(fd) != 0;
  if (bad || rename(SAVE ".new", SAVE)) unlink(SAVE ".new");
  else memcpy(saved, now, sizeof now);
}
int vg_app_open(void) {
  const uint32_t format[4] = {RATE, 1, 1, 0};
  int fd = open(SAVE, O_RDONLY);
  if (fd >= 0) {
    if (read(fd, saved, sizeof saved) < 2 || saved[0] >= FLOORS) memset(saved, 0, sizeof saved);
    close(fd);
  }
  speaker = open(SPEAKER, O_WRONLY | O_NONBLOCK);
  if (speaker >= 0 && ioctl(speaker, AUDIO_CONFIG, format) < 0) { close(speaker); speaker = -1; }
  scene_open(BAKERS, BAKERS - 1);
  size(VG_W / 2, VG_SAFE_H / 2);
  density(1);
#ifdef NIGHT_DEMO
  boot(DEMO_FLOOR, 0);
  restore(0, 0, 0);
  sounding = 1;
#else
  boot(saved[0], saved[1] & 1);
  if (saved[0]) restore(saved[2], saved[3], saved[4] + saved[5] * 256);
#endif
  return 0;
}
static float within(int v, int most) { return (float)(v < 0 ? 0 : v > most ? most : v) * .5f; }
void vg_app_event(const VgEvent *e) {
  static int down;
  if (e->type < VG_TOUCH_DOWN || e->type > VG_TOUCH_UP) return;
  if (e->type == VG_TOUCH_DOWN) {
    if (e->y < 0) return; /* the system's bar */
    down = sounding = 1; /* as in the browser, sound starts with the first touch */
  }
  if (!down) return;
  if (e->type == VG_TOUCH_UP) down = 0;
#ifndef NIGHT_DEMO
  contact(e->type, within(e->x, VG_W - 2), within(e->y, VG_SAFE_H - 2));
#endif
  touched = 1;
}
void vg_app_focus(int focused) {
  if (!focused) { contact(VG_TOUCH_UP, 0, 0); pauseGame(); save(1); }
  last = sent = 0; /* time away does not count */
  touched = 1;
}
/* Keeps a little sound queued by the clock; after a stall it starts again rather than running late. */
static void sound(uint64_t now) {
  if (!sounding || speaker < 0) return;
  uint64_t heard = (now - heard_from) * RATE / 1000000;
  if (!sent || heard > sent) { heard_from = now; heard = sent = 0; }
  for (int n; (n = (int)(heard + AHEAD - sent)) > 0; sent += (uint64_t)n) {
    if (n > BLOCK) n = BLOCK;
    if (write(speaker, audio(n, RATE), (size_t)n * 2) < 0) { sent += (uint64_t)n; return; }
  }
}
#ifdef NIGHT_DEMO
int vg_app_frame(uint64_t now) {
  static int frame, next;
  for (; next < DEMO_EVENTS && demo_events[next].frame == frame; next++) contact(demo_events[next].kind, demo_events[next].x, demo_events[next].y);
  advance(frame++ ? 0.016666666984558105f : .016f);
  sound(now);
  scene_frame(sim_view());
  return frame >= DEMO_FRAMES;
}
#else
int vg_app_frame(uint64_t now) {
  int still = status(S_MODE) == PAUSED && !touched;
  float dt = last ? (float)(now - last) * 1e-6f : 0;
  advance(dt < .09f ? dt : .09f);
  last = now;
  touched = 0;
  sound(now);
  save(0);
  if (!still || status(S_MODE) != PAUSED) scene_frame(sim_view()); /* a settled pause menu does not change */
  return 0;
}
#endif
void vg_app_close(void) {
  save(1);
  if (speaker >= 0) close(speaker);
}
