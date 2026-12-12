#ifndef RENDER_H
#define RENDER_H

#include "camera.h"
#include "sim/sim.h"

/* Progress marks for the startup diagnostic (see BOOT_DIAG in render.c). They
 * paint the screen a solid colour so a hang on real hardware shows where it
 * stopped. They do nothing once the first frame has been presented. */
enum {
    DIAG_LOOP_READY,   /* main loop about to start */
    DIAG_INPUT_READ,   /* first controller read done */
    DIAG_FRAME_START,
    DIAG_GROUND,
    DIAG_STANDS,
    DIAG_HOOPS,
    DIAG_PLAYER,
    DIAG_HUD,
    DIAG_PRESENT,
    DIAG_STAGE_COUNT
};
void render_diag_mark(int stage);

/* Set up video and GX. Call once, before render_frame. */
void render_init(void);

/* Draw one frame and present it. Blocks until the next vertical sync. */
void render_frame(const SimWorld *w, const Camera *cam);

#endif
