#ifndef CAMERA_H
#define CAMERA_H

#include "sim/sim.h"

typedef struct {
    vec3 pos;
    vec3 look;
} Camera;

/* Jump straight to the ideal chase position (use on start and reset). */
void camera_snap(Camera *c, const SimPlayer *p);

/* Ease towards the chase position. Call once per simulation step. */
void camera_update(Camera *c, const SimPlayer *p);

#endif
