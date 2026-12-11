#ifndef RENDER_H
#define RENDER_H

#include "camera.h"
#include "sim/sim.h"

/* Set up video and GX. Call once, before render_frame. */
void render_init(void);

/* Draw one frame and present it. Blocks until the next vertical sync. */
void render_frame(const SimWorld *w, const Camera *cam);

#endif
