#include "camera.h"

#include <math.h>

#define CAM_BACK 9.0f      /* metres behind the rider */
#define CAM_UP 2.6f        /* metres above the rider */
#define CAM_MIN_Y 0.8f
#define LOOK_AHEAD 6.0f    /* aim a little in front of the rider */
#define POS_STIFFNESS 6.0f /* higher = tighter follow */
#define LOOK_STIFFNESS 10.0f

static void ideal(const SimPlayer *p, vec3 *pos, vec3 *look)
{
    vec3 f = sim_forward(p);

    *pos = v3_sub(p->pos, v3_scale(f, CAM_BACK));
    pos->y += CAM_UP;
    if (pos->y < CAM_MIN_Y)
        pos->y = CAM_MIN_Y;
    *look = v3_add(p->pos, v3_scale(f, LOOK_AHEAD));
}

void camera_snap(Camera *c, const SimPlayer *p)
{
    ideal(p, &c->pos, &c->look);
}

void camera_update(Camera *c, const SimPlayer *p)
{
    vec3 pos, look;

    ideal(p, &pos, &look);
    c->pos = v3_lerp(c->pos, pos, 1.0f - expf(-POS_STIFFNESS * SIM_DT));
    c->look = v3_lerp(c->look, look, 1.0f - expf(-LOOK_STIFFNESS * SIM_DT));
}
