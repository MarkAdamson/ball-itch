/* Host-side tests for the flight simulation. Build and run: make -C test */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "sim/sim.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        checks++;                                                          \
        if (!(cond)) {                                                     \
            failures++;                                                    \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                  \
    } while (0)

static SimInput idle(void)
{
    SimInput in = { 0.0f, 0.0f, 0, 0 };
    return in;
}

static void run(SimWorld *w, const SimInput *in, int steps)
{
    int i;
    for (i = 0; i < steps; i++)
        sim_step(w, in);
}

static int inside_bounds(const SimWorld *w)
{
    float x = w->p.pos.x / BOUND_A;
    float z = w->p.pos.z / BOUND_B;
    return x * x + z * z <= 1.0001f && w->p.pos.y >= FLOOR_Y - 0.0001f &&
           w->p.pos.y <= CEILING_Y + 0.0001f;
}

static void test_level_flight(void)
{
    SimWorld w;
    SimInput in = idle();
    vec3 start;

    sim_init(&w);
    start = w.p.pos;
    run(&w, &in, 120);
    CHECK(fabsf(w.p.speed - SIM_CRUISE_SPEED) < 0.01f);
    CHECK(w.p.pos.x > start.x + 25.0f);          /* yaw 0 flies along +X */
    CHECK(fabsf(w.p.pos.z - start.z) < 0.01f);
    CHECK(fabsf(w.p.pos.y - start.y) < 0.01f);
}

static void test_turn_right(void)
{
    SimWorld w;
    SimInput in = idle();

    sim_init(&w);
    in.turn = 1.0f;
    run(&w, &in, 24);
    CHECK(w.p.yaw < -0.5f);
    CHECK(w.p.pos.z > 0.5f);   /* the pilot's right is +Z when facing +X */
    CHECK(w.p.roll > 0.1f);    /* banks right */
}

static void test_pitch_direction(void)
{
    SimWorld w;
    SimInput in = idle();
    float y0;

    sim_init(&w);
    y0 = w.p.pos.y;
    in.pitch = 1.0f;
    run(&w, &in, 30);
    CHECK(w.p.pos.y > y0 + 1.0f);   /* nose up climbs */

    sim_init(&w);
    in.pitch = -1.0f;
    run(&w, &in, 30);
    CHECK(w.p.pos.y < y0 - 1.0f);   /* nose down descends */
}

static void test_boost_and_brake(void)
{
    SimWorld w;
    SimInput in = idle();
    int i;

    sim_init(&w);
    in.boost = 1;
    run(&w, &in, 60);
    CHECK(w.p.speed > SIM_BOOST_SPEED - 1.0f);
    CHECK(w.p.boost < 0.7f && w.p.boost > 0.5f);

    /* Hold boost until empty, pinning position so the walls stay out of it. */
    for (i = 0; i < 240; i++) {
        sim_step(&w, &in);
        w.p.pos = v3(0.0f, 20.0f, 0.0f);
    }
    CHECK(w.p.boost <= 0.0001f);
    CHECK(fabsf(w.p.speed - SIM_CRUISE_SPEED) < 0.5f);   /* back to cruise */

    /* Releasing recharges it. */
    in.boost = 0;
    for (i = 0; i < 300; i++) {
        sim_step(&w, &in);
        w.p.pos = v3(0.0f, 20.0f, 0.0f);
    }
    CHECK(w.p.boost > 0.5f);

    sim_init(&w);
    in = idle();
    in.brake = 1;
    run(&w, &in, 60);
    CHECK(w.p.speed < 6.0f);
}

static void test_bounds(void)
{
    SimWorld w;
    SimInput in = idle();
    int i, ok = 1;

    /* Straight into the wall. */
    sim_init(&w);
    for (i = 0; i < 900; i++) {
        sim_step(&w, &in);
        ok &= inside_bounds(&w);
    }
    CHECK(ok);

    /* Straight up into the ceiling. */
    sim_init(&w);
    in.pitch = 1.0f;
    ok = 1;
    for (i = 0; i < 1800; i++) {
        sim_step(&w, &in);
        ok &= inside_bounds(&w);
    }
    CHECK(ok);
    CHECK(w.p.pos.y > CEILING_Y - 1.0f);

    /* Straight down into the floor. */
    sim_init(&w);
    in.pitch = -1.0f;
    ok = 1;
    for (i = 0; i < 600; i++) {
        sim_step(&w, &in);
        ok &= inside_bounds(&w);
    }
    CHECK(ok);
    CHECK(fabsf(w.p.pos.y - FLOOR_Y) < 0.01f);
}

static void test_hoop_pass(void)
{
    SimWorld w;
    SimInput in = idle();
    vec3 c = sim_hoop_center(1);

    /* Dead centre through hoop 1. */
    sim_init(&w);
    w.p.pos = v3(c.x - 3.0f, c.y, c.z);
    run(&w, &in, 60);
    CHECK(w.total_hoops == 1);
    CHECK(w.hoop_hits[1] == 1);
    CHECK(w.hoop_hits[0] == 0 && w.hoop_hits[2] == 0);

    /* Between hoops: misses all of them. */
    sim_init(&w);
    w.p.pos = v3(c.x - 3.0f, c.y, c.z + 4.0f);
    run(&w, &in, 60);
    CHECK(w.total_hoops == 0);

    /* Clipping the rim counts, just outside does not. */
    sim_init(&w);
    w.p.pos = v3(c.x - 3.0f, c.y + SIM_HOOP_RADIUS - 0.1f, c.z);
    run(&w, &in, 60);
    CHECK(w.total_hoops == 1);

    sim_init(&w);
    w.p.pos = v3(c.x - 3.0f, c.y + SIM_HOOP_RADIUS + 0.3f, c.z);
    run(&w, &in, 60);
    CHECK(w.total_hoops == 0);

    /* The far end works too, flying the other way. */
    sim_init(&w);
    c = sim_hoop_center(4);
    w.p.yaw = SIM_PI;
    w.p.pos = v3(c.x + 3.0f, c.y, c.z);
    w.p.vel = v3_scale(sim_forward(&w.p), w.p.speed);
    run(&w, &in, 60);
    CHECK(w.hoop_hits[4] == 1);
}

static SimInput scripted(int i)
{
    SimInput in;
    in.turn = sinf((float)i * 0.021f);
    in.pitch = sinf((float)i * 0.013f + 1.0f);
    in.boost = (i / 90) % 3 == 0;
    in.brake = (i / 150) % 4 == 1;
    return in;
}

static void test_determinism_and_clamping(void)
{
    SimWorld a, b;
    SimInput hi = idle(), lim = idle();
    int i;

    sim_init(&a);
    sim_init(&b);
    for (i = 0; i < 3000; i++) {
        SimInput in = scripted(i);
        sim_step(&a, &in);
        sim_step(&b, &in);
    }
    CHECK(memcmp(&a.p, &b.p, sizeof(SimPlayer)) == 0);
    CHECK(a.tick == b.tick && a.total_hoops == b.total_hoops);

    /* Out-of-range inputs behave exactly like the clamped ones. */
    sim_init(&a);
    sim_init(&b);
    hi.turn = 5.0f;
    hi.pitch = -9.0f;
    lim.turn = 1.0f;
    lim.pitch = -1.0f;
    run(&a, &hi, 100);
    run(&b, &lim, 100);
    CHECK(memcmp(&a.p, &b.p, sizeof(SimPlayer)) == 0);
}

static void test_no_nans(void)
{
    SimWorld w;
    int i;
    int ok = 1;

    sim_init(&w);
    for (i = 0; i < 20000; i++) {
        SimInput in = scripted(i);
        sim_step(&w, &in);
        ok &= isfinite(w.p.pos.x) && isfinite(w.p.pos.y) && isfinite(w.p.pos.z);
        ok &= inside_bounds(&w);
    }
    CHECK(ok);
}

int main(void)
{
    test_level_flight();
    test_turn_right();
    test_pitch_direction();
    test_boost_and_brake();
    test_bounds();
    test_hoop_pass();
    test_determinism_and_clamping();
    test_no_nans();

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
