#include "sim.h"

#include <math.h>
#include <string.h>

/* ---- Tuning ------------------------------------------------------------ */

#define YAW_RATE_SLOW 2.8f  /* rad/s at low speed */
#define YAW_RATE_FAST 1.7f  /* rad/s at max speed: fast brooms turn wider */
#define PITCH_RATE 1.6f     /* rad/s */
#define PITCH_MAX 1.2f      /* radians, about 69 degrees */

#define MIN_SPEED 3.0f
#define BRAKE_SPEED 5.0f
#define ACCEL 22.0f         /* m/s^2 towards a higher target speed */
#define BOOST_ACCEL 34.0f
#define DECEL 26.0f         /* m/s^2 towards a lower target speed */
#define SLOPE_EFFECT 7.0f   /* climbing slows you, diving speeds you up */

#define GRIP 4.0f           /* how fast velocity follows facing; lower = drifty */
#define BOOST_DRAIN 0.4f    /* energy per second */
#define BOOST_REGEN 0.12f
#define BANK_MAX 0.6f       /* radians of visual roll at full turn */
#define BANK_RATE 8.0f
#define WALL_DRAG 2.0f      /* fraction of speed lost per second on contact */

static const float HOOP_Z[3] = { -8.0f, 0.0f, 8.0f };
static const float HOOP_Y[3] = { 10.0f, 14.0f, 10.0f };

/* ---- Helpers ----------------------------------------------------------- */

vec3 sim_hoop_center(int i)
{
    int end = i / 3;
    int k = i % 3;
    return v3(end == 0 ? SIM_GOAL_X : -SIM_GOAL_X, HOOP_Y[k], HOOP_Z[k]);
}

vec3 sim_forward(const SimPlayer *p)
{
    float cp = cosf(p->pitch);
    return v3(cp * cosf(p->yaw), sinf(p->pitch), -cp * sinf(p->yaw));
}

static float wrap_pi(float a)
{
    while (a > SIM_PI)
        a -= 2.0f * SIM_PI;
    while (a < -SIM_PI)
        a += 2.0f * SIM_PI;
    return a;
}

/* ---- Setup ------------------------------------------------------------- */

void sim_reset_player(SimWorld *w)
{
    SimPlayer *p = &w->p;
    memset(p, 0, sizeof(*p));
    p->pos = v3(-30.0f, 12.0f, 0.0f);
    p->speed = SIM_CRUISE_SPEED;
    p->boost = 1.0f;
    p->vel = v3_scale(sim_forward(p), p->speed);
}

void sim_init(SimWorld *w)
{
    memset(w, 0, sizeof(*w));
    sim_reset_player(w);
}

/* ---- Step -------------------------------------------------------------- */

/* Count a pass when the movement segment a->b crosses a hoop's plane inside
 * the ring. Direction does not matter for the prototype. */
static void check_hoops(SimWorld *w, vec3 a, vec3 b)
{
    int i;
    for (i = 0; i < SIM_HOOP_COUNT; i++) {
        vec3 c = sim_hoop_center(i);
        float da = a.x - c.x;
        float db = b.x - c.x;
        if (da * db < 0.0f) {
            float t = da / (da - db);
            float dy = (a.y + (b.y - a.y) * t) - c.y;
            float dz = (a.z + (b.z - a.z) * t) - c.z;
            if (dy * dy + dz * dz <= SIM_HOOP_RADIUS * SIM_HOOP_RADIUS) {
                w->hoop_hits[i]++;
                w->hoop_hit_tick[i] = w->tick;
                w->total_hoops++;
            }
        }
    }
}

static void apply_bounds(SimWorld *w)
{
    SimPlayer *p = &w->p;
    float k;

    if (p->pos.y < FLOOR_Y) {
        p->pos.y = FLOOR_Y;
        if (p->vel.y < 0.0f)
            p->vel.y = 0.0f;
        w->wall_contact = 1;
    } else if (p->pos.y > CEILING_Y) {
        p->pos.y = CEILING_Y;
        if (p->vel.y > 0.0f)
            p->vel.y = 0.0f;
        w->wall_contact = 1;
    }

    k = (p->pos.x * p->pos.x) / (BOUND_A * BOUND_A) +
        (p->pos.z * p->pos.z) / (BOUND_B * BOUND_B);
    if (k > 1.0f) {
        float s = 1.0f / sqrtf(k);
        float nx, nz, nl, vn;

        p->pos.x *= s;
        p->pos.z *= s;

        /* Outward normal of the ellipse at the new position. */
        nx = p->pos.x / (BOUND_A * BOUND_A);
        nz = p->pos.z / (BOUND_B * BOUND_B);
        nl = sqrtf(nx * nx + nz * nz);
        nx /= nl;
        nz /= nl;

        vn = p->vel.x * nx + p->vel.z * nz;
        if (vn > 0.0f) {
            p->vel.x -= vn * nx;
            p->vel.z -= vn * nz;
        }
        w->wall_contact = 1;
    }

    if (w->wall_contact) {
        p->speed *= 1.0f - WALL_DRAG * SIM_DT;
        if (p->speed < MIN_SPEED)
            p->speed = MIN_SPEED;
    }
}

void sim_step(SimWorld *w, const SimInput *in)
{
    SimPlayer *p = &w->p;
    const float dt = SIM_DT;
    float turn = clampf(in->turn, -1.0f, 1.0f);
    float pitch_in = clampf(in->pitch, -1.0f, 1.0f);
    float speed_frac, yaw_rate, target, accel, k;
    int boosting;
    vec3 prev = p->pos;
    vec3 fwd;

    /* Steering. */
    speed_frac = clampf(p->speed / SIM_MAX_SPEED, 0.0f, 1.0f);
    yaw_rate = lerpf(YAW_RATE_SLOW, YAW_RATE_FAST, speed_frac);
    p->yaw = wrap_pi(p->yaw - turn * yaw_rate * dt);
    p->pitch = clampf(p->pitch + pitch_in * PITCH_RATE * dt, -PITCH_MAX, PITCH_MAX);

    /* Speed. */
    boosting = in->boost && p->boost > 0.0f;
    target = SIM_CRUISE_SPEED;
    if (boosting)
        target = SIM_BOOST_SPEED;
    else if (in->brake)
        target = BRAKE_SPEED;
    target -= sinf(p->pitch) * SLOPE_EFFECT;
    target = clampf(target, MIN_SPEED, SIM_MAX_SPEED);

    accel = boosting ? BOOST_ACCEL : ACCEL;
    if (p->speed < target) {
        p->speed += accel * dt;
        if (p->speed > target)
            p->speed = target;
    } else {
        p->speed -= DECEL * dt;
        if (p->speed < target)
            p->speed = target;
    }

    /* Boost energy. Holding boost on an empty tank does not recharge it. */
    if (boosting) {
        p->boost = clampf(p->boost - BOOST_DRAIN * dt, 0.0f, 1.0f);
    } else if (!in->boost) {
        p->boost = clampf(p->boost + BOOST_REGEN * dt, 0.0f, 1.0f);
    }

    /* Velocity follows the facing direction with some slide. */
    fwd = sim_forward(p);
    k = 1.0f - expf(-GRIP * dt);
    p->vel = v3_lerp(p->vel, v3_scale(fwd, p->speed), k);
    p->pos = v3_add(p->pos, v3_scale(p->vel, dt));

    /* Visual bank. */
    p->roll += (turn * BANK_MAX - p->roll) * (1.0f - expf(-BANK_RATE * dt));

    w->wall_contact = 0;
    apply_bounds(w);
    check_hoops(w, prev, p->pos);

    w->tick++;
}
