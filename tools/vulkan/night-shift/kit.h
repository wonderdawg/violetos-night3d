/* The building kit's way out: included at the end of the reference's own art code. */
void art_face(float x, float y, float h, float ux, float uy, float uh, float vx, float vy, float vh, uint32_t color);
static void quad(Screen p, Screen u, Screen v, U c) {
  if (absf(u.x * v.y - u.y * v.x) >= .005f) art_face(p.x, p.y, p.h, u.x, u.y, u.h, v.x, v.y, v.h, c);
}
void art_build(int floor) { build(floor); } /* calls art_face() for every face, in painting order */
int art_size(int side) { return side ? spanZ : spanX; }
const float *art_roof(void) { return roof; } /* 640 x 512 heights, 16 a metre */
