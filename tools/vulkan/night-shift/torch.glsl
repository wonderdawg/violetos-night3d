/* What torch.vert tells torch.frag. A block of torch light is drawn in one of five ways; torch.c chooses. */
layout(constant_id = 0) const int KIND = 0; /* FOG, FLAT, LIT, MIXED or NEAR of shared.h */
#ifdef VERTEX
#define IO out
#else
#define IO in
#endif
layout(location = 0) IO vec2 mist_light; /* mist; light on a level surface that is all lit */
layout(location = 1) IO vec4 tint;       /* the torch's colour under the picture's grading; the grading's green alone */
layout(location = 2) IO vec3 grain_at;   /* in the paper; a hit's tint */
layout(location = 3) IO vec2 uv;         /* in the building's pictures */
layout(location = 4) IO vec4 along;      /* the ground under a pixel, along and across the beam; its place in the picture of heights */
layout(location = 5) IO vec4 terms;      /* mist that only some pixels see: those no higher than this, */
layout(location = 6) flat IO vec4 level; /* and in the first `rays` of them only where the slice at that height is lit */
layout(location = 7) flat IO vec4 cone;  /* lamp's height, how its axis climbs, spread, range */
layout(location = 8) flat IO vec3 rise;  /* how depth moves along and across a metre up; alarm */
layout(location = 9) flat IO ivec4 what; /* row of the rays; rays; how the surface is lit, as in torch.c; slices of a near block */
