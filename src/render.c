/*
 * Grey-box renderer for GameCube (libogc / GX).
 *
 * Everything is flat-coloured geometry: no textures, no lighting, no fonts.
 * The HUD is bars and pips so the prototype does not need any text rendering.
 * This is the only file that talks to video hardware; the simulation never
 * sees it.
 */

#include "render.h"

#include <gccore.h>
#include <malloc.h>
#include <math.h>
#include <string.h>

#define FIFO_SIZE (256 * 1024)
#define ELL_SEG 48

/* Boot diagnostic for real hardware. With this on, startup shows solid colours
 * for about a second each before the game appears:
 *   RED    video output works (drawn straight to the framebuffer, no GX)
 *   GREEN  the GPU can render and copy to the framebuffer
 *   then   the game
 * Whichever colour is the last one you see tells us where it stops.
 * Set to 0 once video is confirmed working. */
#define BOOT_DIAG 1
#define DIAG_FRAMES 90

static GXRModeObj *rmode;
static void *xfb[2] = { NULL, NULL };
static int fb = 0;

static const GXColor COL_SKY = { 120, 170, 225, 255 };
#if BOOT_DIAG
static const GXColor COL_DIAG_GREEN = { 0, 200, 0, 255 };

static void diag_wait(int frames)
{
    while (frames-- > 0)
        VIDEO_WaitVSync();
}
#endif
static const GXColor COL_SURROUND = { 46, 92, 52, 255 };
static const GXColor COL_PITCH = { 74, 140, 70, 255 };
static const GXColor COL_GRID = { 62, 120, 60, 255 };
static const GXColor COL_LINE = { 235, 235, 225, 255 };
static const GXColor COL_SHADOW = { 28, 70, 32, 255 };
static const GXColor COL_HOOP = { 240, 190, 50, 255 };
static const GXColor COL_HOOP_HIT = { 130, 255, 160, 255 };
static const GXColor COL_POLE = { 200, 200, 195, 255 };
static const GXColor COL_STAND = { 150, 150, 160, 255 };
static const GXColor COL_BROOM = { 120, 80, 40, 255 };
static const GXColor COL_BRISTLES = { 205, 170, 100, 255 };
static const GXColor COL_RIDER = { 190, 40, 40, 255 };
static const GXColor COL_HEAD = { 235, 200, 170, 255 };
static const GXColor COL_HUD_BACK = { 0, 0, 0, 120 };
static const GXColor COL_HUD_SPEED = { 240, 240, 240, 255 };
static const GXColor COL_HUD_BOOST = { 255, 170, 40, 255 };
static const GXColor COL_HUD_PIP_ON = { 240, 190, 50, 255 };
static const GXColor COL_HUD_PIP_OFF = { 0, 0, 0, 110 };

/* ---- Boot diagnostic: progress colours for the first frame -------------
 *
 * Before each step of startup and of the first frame, the screen is painted a
 * solid colour straight into the framebuffer (no GPU involved). If the program
 * stops, the TV keeps the last colour, which says how far it got:
 *
 *   GREEN    video setup finished, stuck before the main loop starts
 *   LIME     main loop reached, stuck reading the controller
 *   SILVER   input read, stuck starting the first frame
 *   BLUE     frame started, stuck in camera/projection setup or the ground
 *   YELLOW   drawing the ground
 *   FUCHSIA  drawing the stands
 *   AQUA     drawing the hoops
 *   PURPLE   drawing the player
 *   WHITE    drawing the HUD
 *   TEAL     presenting the finished frame
 *
 * After the first frame completes the marks switch off.
 */
#if BOOT_DIAG
static int diag_active = 1;

void render_diag_mark(int stage)
{
    static const u32 colors[DIAG_STAGE_COUNT] = {
        COLOR_LIME, COLOR_SILVER, COLOR_BLUE, COLOR_YELLOW, COLOR_FUCHSIA,
        COLOR_AQUA, COLOR_PURPLE, COLOR_WHITE, COLOR_TEAL
    };

    if (!diag_active || stage < 0 || stage >= DIAG_STAGE_COUNT)
        return;
    GX_DrawDone(); /* a hang in the previous step shows up here, before the new colour */
    VIDEO_ClearFrameBuffer(rmode, xfb[0], colors[stage]);
    VIDEO_Flush();
}
#else
void render_diag_mark(int stage)
{
    (void)stage;
}
#endif

/* ---- Small drawing helpers ------------------------------------------- */

static inline void vtx(float x, float y, float z, GXColor c)
{
    GX_Position3f32(x, y, z);
    GX_Color4u8(c.r, c.g, c.b, c.a);
}

static GXColor shade(GXColor c, float f)
{
    GXColor o = { (u8)(c.r * f), (u8)(c.g * f), (u8)(c.b * f), c.a };
    return o;
}

static GXColor mix(GXColor a, GXColor b, float t)
{
    GXColor o = { (u8)(a.r + (b.r - a.r) * t), (u8)(a.g + (b.g - a.g) * t),
                  (u8)(a.b + (b.b - a.b) * t), 255 };
    return o;
}

/* Axis-aligned box with per-face shading so flat colours still read as 3D. */
static void box(float cx, float cy, float cz, float hx, float hy, float hz, GXColor c)
{
    float x0 = cx - hx, x1 = cx + hx;
    float y0 = cy - hy, y1 = cy + hy;
    float z0 = cz - hz, z1 = cz + hz;
    GXColor top = shade(c, 1.0f);
    GXColor bot = shade(c, 0.5f);
    GXColor end = shade(c, 0.8f);
    GXColor side = shade(c, 0.65f);

    GX_Begin(GX_QUADS, GX_VTXFMT0, 24);
    vtx(x0, y1, z0, top); vtx(x1, y1, z0, top); vtx(x1, y1, z1, top); vtx(x0, y1, z1, top);
    vtx(x0, y0, z0, bot); vtx(x0, y0, z1, bot); vtx(x1, y0, z1, bot); vtx(x1, y0, z0, bot);
    vtx(x1, y0, z0, end); vtx(x1, y0, z1, end); vtx(x1, y1, z1, end); vtx(x1, y1, z0, end);
    vtx(x0, y0, z0, end); vtx(x0, y1, z0, end); vtx(x0, y1, z1, end); vtx(x0, y0, z1, end);
    vtx(x0, y0, z1, side); vtx(x0, y1, z1, side); vtx(x1, y1, z1, side); vtx(x1, y0, z1, side);
    vtx(x0, y0, z0, side); vtx(x1, y0, z0, side); vtx(x1, y1, z0, side); vtx(x0, y1, z0, side);
    GX_End();
}

static void ellipse_fill(float a, float b, float y, GXColor c)
{
    int i;

    GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT0, ELL_SEG + 2);
    vtx(0.0f, y, 0.0f, c);
    for (i = 0; i <= ELL_SEG; i++) {
        float t = 2.0f * SIM_PI * (float)i / (float)ELL_SEG;
        vtx(a * cosf(t), y, b * sinf(t), c);
    }
    GX_End();
}

static void ellipse_line(float a, float b, float y, GXColor c)
{
    int i;

    GX_Begin(GX_LINESTRIP, GX_VTXFMT0, ELL_SEG + 1);
    for (i = 0; i <= ELL_SEG; i++) {
        float t = 2.0f * SIM_PI * (float)i / (float)ELL_SEG;
        vtx(a * cosf(t), y, b * sinf(t), c);
    }
    GX_End();
}

/* A ring lying in the plane x = cx (hoops face along the pitch). */
static void ring_x(float cx, float cy, float cz, float r, GXColor c)
{
    int i;

    GX_Begin(GX_LINESTRIP, GX_VTXFMT0, 25);
    for (i = 0; i <= 24; i++) {
        float t = 2.0f * SIM_PI * (float)i / 24.0f;
        vtx(cx, cy + r * cosf(t), cz + r * sinf(t), c);
    }
    GX_End();
}

static void hud_rect(float x, float y, float w, float h, GXColor c)
{
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    vtx(x, y, -1.0f, c);
    vtx(x + w, y, -1.0f, c);
    vtx(x + w, y + h, -1.0f, c);
    vtx(x, y + h, -1.0f, c);
    GX_End();
}

/* ---- Setup ------------------------------------------------------------ */

void render_init(void)
{
    void *fifo;
    f32 yscale;
    u32 xfb_height;

    VIDEO_Init();
    rmode = VIDEO_GetPreferredMode(NULL);

    xfb[0] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
    xfb[1] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
    VIDEO_Configure(rmode);
    /* Framebuffer memory starts with whatever was there before. Clear it so
     * garbage is never shown. */
    VIDEO_ClearFrameBuffer(rmode, xfb[0], COLOR_BLACK);
    VIDEO_ClearFrameBuffer(rmode, xfb[1], COLOR_BLACK);
    VIDEO_SetNextFramebuffer(xfb[fb]);
    VIDEO_SetBlack(FALSE);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (rmode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();

#if BOOT_DIAG
    VIDEO_ClearFrameBuffer(rmode, xfb[0], COLOR_RED);
    VIDEO_Flush();
    diag_wait(DIAG_FRAMES);
#endif

    fifo = memalign(32, FIFO_SIZE);
    memset(fifo, 0, FIFO_SIZE);
    GX_Init(fifo, FIFO_SIZE);

    GX_SetCopyClear(COL_SKY, GX_MAX_Z24);
    GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
    yscale = GX_GetYScaleFactor(rmode->efbHeight, rmode->xfbHeight);
    xfb_height = GX_SetDispCopyYScale(yscale);
    GX_SetScissor(0, 0, rmode->fbWidth, rmode->efbHeight);
    GX_SetDispCopySrc(0, 0, rmode->fbWidth, rmode->efbHeight);
    GX_SetDispCopyDst(rmode->fbWidth, xfb_height);
    GX_SetCopyFilter(rmode->aa, rmode->sample_pattern, GX_TRUE, rmode->vfilter);
    GX_SetFieldMode(rmode->field_rendering,
                    ((rmode->viHeight == 2 * rmode->xfbHeight) ? GX_ENABLE : GX_DISABLE));

    if (rmode->aa)
        GX_SetPixelFmt(GX_PF_RGB565_Z16, GX_ZC_LINEAR);
    else
        GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);

    GX_SetCullMode(GX_CULL_NONE);
    GX_CopyDisp(xfb[fb], GX_TRUE);
    GX_SetDispCopyGamma(GX_GM_1_0);

    /* One vertex format for everything: float position + RGBA8 colour. */
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetNumChans(1);
    GX_SetNumTexGens(0);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);

#if BOOT_DIAG
    /* The first copy shows stale EFB contents and clears it to green; the
     * second shows the green. */
    GX_SetCopyClear(COL_DIAG_GREEN, GX_MAX_Z24);
    GX_CopyDisp(xfb[0], GX_TRUE);
    GX_CopyDisp(xfb[0], GX_TRUE);
    GX_DrawDone();
    VIDEO_SetNextFramebuffer(xfb[0]);
    VIDEO_Flush();
    diag_wait(DIAG_FRAMES);
    GX_SetCopyClear(COL_SKY, GX_MAX_Z24);
#endif
}

/* ---- Scene pieces ----------------------------------------------------- */

static void draw_ground(const SimWorld *w)
{
    const SimPlayer *p = &w->p;
    float fx = cosf(p->yaw), fz = -sinf(p->yaw);
    float rx = sinf(p->yaw), rz = cosf(p->yaw);
    float x, z;

    /* Ground layers are painted back to front with depth off, so they can
     * never z-fight with each other. Everything else is above them. */
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);

    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    vtx(-250.0f, -0.05f, -250.0f, COL_SURROUND);
    vtx(-250.0f, -0.05f, 250.0f, COL_SURROUND);
    vtx(250.0f, -0.05f, 250.0f, COL_SURROUND);
    vtx(250.0f, -0.05f, -250.0f, COL_SURROUND);
    GX_End();

    ellipse_fill(PITCH_HALF_LEN, PITCH_HALF_WID, 0.0f, COL_PITCH);

    /* A 10 m grid gives a sense of speed and height. */
    GX_SetLineWidth(8, GX_TO_ZERO);
    GX_Begin(GX_LINES, GX_VTXFMT0, 40);
    for (x = -60.0f; x <= 60.0f; x += 10.0f) {
        float t = 1.0f - (x / PITCH_HALF_LEN) * (x / PITCH_HALF_LEN);
        float e = PITCH_HALF_WID * sqrtf(t > 0.0f ? t : 0.0f);
        vtx(x, 0.0f, -e, COL_GRID);
        vtx(x, 0.0f, e, COL_GRID);
    }
    for (z = -30.0f; z <= 30.0f; z += 10.0f) {
        float t = 1.0f - (z / PITCH_HALF_WID) * (z / PITCH_HALF_WID);
        float e = PITCH_HALF_LEN * sqrtf(t > 0.0f ? t : 0.0f);
        vtx(-e, 0.0f, z, COL_GRID);
        vtx(e, 0.0f, z, COL_GRID);
    }
    GX_End();

    GX_SetLineWidth(16, GX_TO_ZERO);
    ellipse_line(PITCH_HALF_LEN, PITCH_HALF_WID, 0.0f, COL_LINE);
    GX_Begin(GX_LINES, GX_VTXFMT0, 2);
    vtx(0.0f, 0.0f, -PITCH_HALF_WID, COL_LINE);
    vtx(0.0f, 0.0f, PITCH_HALF_WID, COL_LINE);
    GX_End();

    /* Shadow directly below the rider: the main altitude cue. */
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    vtx(p->pos.x - fx * 1.6f - rx * 0.5f, 0.02f, p->pos.z - fz * 1.6f - rz * 0.5f, COL_SHADOW);
    vtx(p->pos.x + fx * 1.6f - rx * 0.5f, 0.02f, p->pos.z + fz * 1.6f - rz * 0.5f, COL_SHADOW);
    vtx(p->pos.x + fx * 1.6f + rx * 0.5f, 0.02f, p->pos.z + fz * 1.6f + rz * 0.5f, COL_SHADOW);
    vtx(p->pos.x - fx * 1.6f + rx * 0.5f, 0.02f, p->pos.z - fz * 1.6f + rz * 0.5f, COL_SHADOW);
    GX_End();

    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
}

static void draw_hoops(const SimWorld *w)
{
    int i;

    GX_SetLineWidth(28, GX_TO_ZERO);
    for (i = 0; i < SIM_HOOP_COUNT; i++) {
        vec3 c = sim_hoop_center(i);
        float flash = 0.0f;
        float pole_h = c.y - SIM_HOOP_RADIUS;

        if (w->hoop_hits[i] > 0) {
            flash = 1.0f - (float)(w->tick - w->hoop_hit_tick[i]) / 45.0f;
            flash = flash < 0.0f ? 0.0f : flash;
        }
        ring_x(c.x, c.y, c.z, SIM_HOOP_RADIUS, mix(COL_HOOP, COL_HOOP_HIT, flash));
        box(c.x, pole_h * 0.5f, c.z, 0.15f, pole_h * 0.5f, 0.15f, COL_POLE);
    }
}

static void draw_stands(void)
{
    int i;

    for (i = 0; i < 24; i++) {
        float t = 2.0f * SIM_PI * (float)i / 24.0f;
        float h = 6.0f + (float)((i * 37) % 7);
        GXColor c = shade(COL_STAND, 0.8f + 0.1f * (float)(i % 3));

        box((PITCH_HALF_LEN + 14.0f) * cosf(t), h * 0.5f, (PITCH_HALF_WID + 14.0f) * sinf(t),
            5.0f, h * 0.5f, 3.5f, c);
    }
}

static void draw_player(const SimWorld *w, Mtx view)
{
    const SimPlayer *p = &w->p;
    Mtx mx, mz, my, mt, t1, t2, model, mv;

    /* model = T * Ry(yaw) * Rz(pitch) * Rx(roll); the broom points along +X. */
    guMtxRotRad(mx, 'x', p->roll);
    guMtxRotRad(mz, 'z', p->pitch);
    guMtxRotRad(my, 'y', p->yaw);
    guMtxTrans(mt, p->pos.x, p->pos.y, p->pos.z);
    guMtxConcat(mz, mx, t1);
    guMtxConcat(my, t1, t2);
    guMtxConcat(mt, t2, model);
    guMtxConcat(view, model, mv);
    GX_LoadPosMtxImm(mv, GX_PNMTX0);

    box(0.0f, 0.0f, 0.0f, 1.6f, 0.06f, 0.06f, COL_BROOM);       /* handle */
    box(-1.75f, 0.0f, 0.0f, 0.4f, 0.14f, 0.14f, COL_BRISTLES);  /* bristles */
    box(0.0f, 0.38f, 0.0f, 0.14f, 0.32f, 0.2f, COL_RIDER);      /* torso */
    box(0.05f, 0.88f, 0.0f, 0.14f, 0.14f, 0.14f, COL_HEAD);     /* head */

    GX_LoadPosMtxImm(view, GX_PNMTX0);
}

static void draw_hud(const SimWorld *w)
{
    Mtx44 ortho;
    Mtx ident;
    float sw = (float)rmode->fbWidth;
    float sh = (float)rmode->efbHeight;
    float speed = w->p.speed / SIM_MAX_SPEED;
    int i, lit;

    guOrtho(ortho, 0.0f, sh, 0.0f, sw, 0.0f, 10.0f);
    GX_LoadProjectionMtx(ortho, GX_ORTHOGRAPHIC);
    guMtxIdentity(ident);
    GX_LoadPosMtxImm(ident, GX_PNMTX0);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);

    /* Speed and boost bars, kept inside the TV safe area. */
    hud_rect(40.0f, sh - 66.0f, 204.0f, 36.0f, COL_HUD_BACK);
    hud_rect(42.0f, sh - 64.0f, 200.0f * speed, 14.0f, COL_HUD_SPEED);
    hud_rect(42.0f, sh - 44.0f, 200.0f * w->p.boost, 12.0f, COL_HUD_BOOST);

    /* One pip per hoop passed, up to 20. */
    lit = w->total_hoops > 20 ? 20 : (int)w->total_hoops;
    for (i = 0; i < 20; i++)
        hud_rect(40.0f + 14.0f * (float)i, 40.0f, 10.0f, 10.0f,
                 i < lit ? COL_HUD_PIP_ON : COL_HUD_PIP_OFF);

    GX_SetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
}

/* ---- Frame ------------------------------------------------------------ */

void render_frame(const SimWorld *w, const Camera *cam)
{
    Mtx view;
    Mtx44 proj;
    guVector eye = { cam->pos.x, cam->pos.y, cam->pos.z };
    guVector at = { cam->look.x, cam->look.y, cam->look.z };
    guVector up = { 0.0f, 1.0f, 0.0f };

    render_diag_mark(DIAG_FRAME_START);
    GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
    guPerspective(proj, 62.0f, (f32)rmode->fbWidth / (f32)rmode->efbHeight, 0.3f, 400.0f);
    GX_LoadProjectionMtx(proj, GX_PERSPECTIVE);
    guLookAt(view, &eye, &up, &at);
    GX_LoadPosMtxImm(view, GX_PNMTX0);
    GX_SetColorUpdate(GX_TRUE);

    render_diag_mark(DIAG_GROUND);
    draw_ground(w);
    render_diag_mark(DIAG_STANDS);
    draw_stands();
    render_diag_mark(DIAG_HOOPS);
    draw_hoops(w);
    render_diag_mark(DIAG_PLAYER);
    draw_player(w, view);
    render_diag_mark(DIAG_HUD);
    draw_hud(w);
    render_diag_mark(DIAG_PRESENT);

    /* Present. Z mode must be on here so the copy clears the depth buffer. */
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GX_SetColorUpdate(GX_TRUE);
    fb ^= 1;
    GX_CopyDisp(xfb[fb], GX_TRUE);
    GX_DrawDone();
    VIDEO_SetNextFramebuffer(xfb[fb]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
#if BOOT_DIAG
    diag_active = 0;
#endif
}
