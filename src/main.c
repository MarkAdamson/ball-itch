/*
 * Flying prototype: one rider on a broom over a grey-box pitch.
 *
 *   Control stick   steer (up = nose down; set INVERT_PITCH for the opposite)
 *   R trigger / A   boost (drains a meter, recharges when released)
 *   L trigger / B   brake
 *   Start           reset to the start position
 *   Z               quit
 */

#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <stdlib.h>

#include "camera.h"
#include "render.h"
#include "sim/sim.h"

#define INVERT_PITCH 0
#define STICK_RANGE 72.0f   /* raw stick units that count as full deflection */
#define STICK_DEADZONE 0.12f
#define TRIGGER_THRESHOLD 100
#define STEP_US (1000000 / SIM_HZ)
#define MAX_STEPS_PER_FRAME 5

static float stick_axis(s8 raw)
{
    float v = (float)raw / STICK_RANGE;
    float a;

    if (v > 1.0f)
        v = 1.0f;
    if (v < -1.0f)
        v = -1.0f;
    a = v < 0.0f ? -v : v;
    if (a < STICK_DEADZONE)
        return 0.0f;
    a = (a - STICK_DEADZONE) / (1.0f - STICK_DEADZONE);
    return v < 0.0f ? -a : a;
}

static SimInput read_input(void)
{
    SimInput in;
    u16 held = PAD_ButtonsHeld(0);
    float up = stick_axis(PAD_StickY(0));

    in.turn = stick_axis(PAD_StickX(0));
    /* Stick up is positive. Flight convention: stick forward = nose down. */
    in.pitch = INVERT_PITCH ? up : -up;
    in.boost = (PAD_TriggerR(0) > TRIGGER_THRESHOLD) || (held & PAD_BUTTON_A);
    in.brake = (PAD_TriggerL(0) > TRIGGER_THRESHOLD) || (held & PAD_BUTTON_B);
    return in;
}

int main(void)
{
    SimWorld world;
    Camera cam;
    u64 last;
    u64 acc_us = 0;

    PAD_Init();
    render_init();

    sim_init(&world);
    camera_snap(&cam, &world.p);
    last = gettime();
    render_diag_mark(DIAG_LOOP_READY);

    for (;;) {
        u64 now;
        u16 pressed;
        int steps = 0;
        SimInput in;

        PAD_ScanPads();
        pressed = PAD_ButtonsDown(0);
        if (pressed & PAD_TRIGGER_Z)
            exit(0);
        if (pressed & PAD_BUTTON_START) {
            sim_reset_player(&world);
            camera_snap(&cam, &world.p);
        }

        in = read_input();
        render_diag_mark(DIAG_INPUT_READ);

        /* Fixed-step simulation, decoupled from the display refresh. */
        now = gettime();
        acc_us += ticks_to_microsecs(now - last);
        last = now;
        while (acc_us >= STEP_US && steps < MAX_STEPS_PER_FRAME) {
            sim_step(&world, &in);
            camera_update(&cam, &world.p);
            acc_us -= STEP_US;
            steps++;
        }
        if (steps == MAX_STEPS_PER_FRAME)
            acc_us = 0; /* fell far behind: drop the backlog instead of spiralling */

        render_frame(&world, &cam);
    }

    return 0;
}
