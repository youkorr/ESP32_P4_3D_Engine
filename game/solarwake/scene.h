#pragma once
#include "../../e3d2/adaptive.h"

enum { W = 640, H = 360, GATES = 24 };
typedef struct {
    float distance, lane, bank, flash;
    int passed, lives, score, chain;
} Run;

typedef struct {
    e3d_mesh *track, *hoop, *indexed, *barrier, *tower, *hull, *glass, *jet;
    uint16_t *sky;
} Scene;

bool scene_init(Scene *s, e3d_t *e);
void scene_free(Scene *s);
void scene_draw(const Scene *s, e3d_t *e, const Run *r, bool boost);
int gate_lane(int gate);
void advance(Run *r, float target, float seconds);
Run replay(int frame);
