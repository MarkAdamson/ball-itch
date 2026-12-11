#ifndef SIM_H
#define SIM_H

/*
 * Flight simulation. Portable C: no rendering, no libogc, no wall-clock time.
 * The same code is meant to run on the console (for prediction) and later on
 * the dedicated server, so it must stay deterministic: fixed timestep, inputs
 * in, state out.
 *
 * Coordinates: right-handed, +Y up. The pitch's long axis is X, the short
 * axis is Z. Yaw 0 faces +X; positive yaw turns left (towards -Z).
 */

#include <stdint.h>
#include "vec.h"

#define SIM_HZ 60
#define SIM_DT (1.0f / (float)SIM_HZ)
#define SIM_PI 3.14159265f

/* Arena. The pitch is an ellipse; the flight bound is a little larger. */
#define PITCH_HALF_LEN 60.0f
#define PITCH_HALF_WID 30.0f
#define BOUND_A 64.0f
#define BOUND_B 34.0f
#define FLOOR_Y 1.0f
#define CEILING_Y 45.0f

/* Goals: three hoops at each end of the pitch, facing along X. */
#define SIM_HOOP_COUNT 6
#define SIM_HOOP_RADIUS 2.2f
#define SIM_GOAL_X 52.0f

/* Shared with the HUD. */
#define SIM_CRUISE_SPEED 16.0f
#define SIM_BOOST_SPEED 28.0f
#define SIM_MAX_SPEED 34.0f

typedef struct {
    float turn;  /* -1 (left) .. +1 (right) */
    float pitch; /* -1 (nose down) .. +1 (nose up) */
    int boost;   /* nonzero while boost is held */
    int brake;   /* nonzero while brake is held */
} SimInput;

typedef struct {
    vec3 pos;
    vec3 vel;
    float yaw;   /* radians, about +Y */
    float pitch; /* radians, positive = nose up */
    float roll;  /* radians, positive = banked right (visual only) */
    float speed; /* scalar speed along the facing direction */
    float boost; /* boost energy, 0..1 */
} SimPlayer;

typedef struct {
    SimPlayer p;
    uint32_t tick;
    int wall_contact; /* set for the step in which a bound was touched */
    uint16_t total_hoops;
    uint16_t hoop_hits[SIM_HOOP_COUNT];
    uint32_t hoop_hit_tick[SIM_HOOP_COUNT]; /* valid only if hoop_hits > 0 */
} SimWorld;

void sim_init(SimWorld *w);
void sim_reset_player(SimWorld *w);

/* Advance exactly one fixed step (SIM_DT). */
void sim_step(SimWorld *w, const SimInput *in);

vec3 sim_forward(const SimPlayer *p);
vec3 sim_hoop_center(int index);

#endif
