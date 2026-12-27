const int BONES = 16;
struct Light { vec4 from, axis, more; }; /* source and gain, axis and alarm, spread and range */
struct Box { vec4 at, x, z; };           /* a door in front: see box_top() */
struct Actor {
  vec4 bone[BONES * 4];
  uvec4 pigment[3];
  vec4 bounce, lamp, light; /* under, lantern, key, red */
  ivec4 who;                /* id, 1 if walls are cut away for them, lights near, boxes near */
  uvec4 near;               /* lights, four bits each; boxes */
};
layout(std430, binding = 6) readonly buffer Actors { Light light[12]; Box box[64]; Actor actor[]; };
