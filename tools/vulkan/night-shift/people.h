#ifndef NIGHT_PEOPLE_H
#define NIGHT_PEOPLE_H
#include <stdint.h>
enum { SUIT, GUARD, KNIFE, CASE, POINTS, PARTS };
typedef struct { uint32_t first, count; } Span;
extern Span people_part[PARTS]; /* index runs; the last one's count is the number of points */
void people_open(uint32_t *colors, uint32_t *mesh, uint16_t *index);
#endif
