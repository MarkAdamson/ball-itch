/*
 * Declarations-only stand-in for libogc's <gccore.h>, used by `make -C test syntax`
 * to catch typos and type errors in our GameCube sources on a normal PC.
 *
 * Written from memory of the libogc API. It proves our code is self-consistent
 * against these shapes; it does not prove the shapes match the real library.
 * Never put this on the include path for a real build.
 */
#ifndef STUB_GCCORE_H
#define STUB_GCCORE_H

#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef float f32;

#define TRUE 1
#define FALSE 0

typedef f32 Mtx[3][4];
typedef f32 Mtx44[4][4];
typedef struct { f32 x, y, z; } guVector;
typedef struct { u8 r, g, b, a; } GXColor;

typedef struct {
    u32 viTVMode;
    u16 fbWidth, efbHeight, xfbHeight, viHeight;
    u32 xfbMode;
    u8 field_rendering;
    u8 aa;
    u8 sample_pattern[12][2];
    u8 vfilter[7];
} GXRModeObj;

/* video / system */
#define VI_NON_INTERLACE 1
#define MEM_K0_TO_K1(x) (x)
void VIDEO_Init(void);
GXRModeObj *VIDEO_GetPreferredMode(GXRModeObj *mode);
void *SYS_AllocateFramebuffer(GXRModeObj *rmode);
void VIDEO_Configure(GXRModeObj *rmode);
void VIDEO_SetNextFramebuffer(void *fb);
void VIDEO_SetBlack(int black);
void VIDEO_Flush(void);
void VIDEO_ClearFrameBuffer(GXRModeObj *rmode, void *fb, u32 color);
#define COLOR_BLACK 0x00800080
#define COLOR_RED 0x4C544CFF
#define COLOR_LIME 1
#define COLOR_SILVER 2
#define COLOR_BLUE 3
#define COLOR_YELLOW 4
#define COLOR_FUCHSIA 5
#define COLOR_AQUA 6
#define COLOR_PURPLE 7
#define COLOR_WHITE 8
#define COLOR_TEAL 9
void VIDEO_WaitVSync(void);

/* pad */
#define PAD_BUTTON_A 0x0100
#define PAD_BUTTON_B 0x0200
#define PAD_BUTTON_START 0x1000
#define PAD_TRIGGER_Z 0x0010
u32 PAD_Init(void);
u32 PAD_ScanPads(void);
u16 PAD_ButtonsDown(int chan);
u16 PAD_ButtonsHeld(int chan);
s8 PAD_StickX(int chan);
s8 PAD_StickY(int chan);
u8 PAD_TriggerL(int chan);
u8 PAD_TriggerR(int chan);

/* gu math */
void guMtxIdentity(Mtx mt);
void guMtxRotRad(Mtx mt, char axis, f32 rad);
void guMtxTrans(Mtx mt, f32 x, f32 y, f32 z);
void guMtxConcat(Mtx a, Mtx b, Mtx ab);
void guLookAt(Mtx mt, guVector *cam, guVector *up, guVector *look);
void guPerspective(Mtx44 mt, f32 fovy, f32 aspect, f32 n, f32 f);
void guOrtho(Mtx44 mt, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f);

/* gx */
#define GX_MAX_Z24 0x00ffffff
#define GX_TRUE 1
#define GX_FALSE 0
#define GX_ENABLE 1
#define GX_DISABLE 0
#define GX_ALWAYS 7
#define GX_LEQUAL 3
#define GX_PF_RGB565_Z16 2
#define GX_PF_RGB8_Z24 0
#define GX_ZC_LINEAR 0
#define GX_CULL_NONE 0
#define GX_GM_1_0 0
#define GX_VTXFMT0 0
#define GX_VA_POS 9
#define GX_VA_CLR0 11
#define GX_DIRECT 1
#define GX_POS_XYZ 1
#define GX_F32 4
#define GX_CLR_RGBA 1
#define GX_RGBA8 5
#define GX_TEVSTAGE0 0
#define GX_TEXCOORDNULL 0xff
#define GX_TEXMAP_NULL 0xff
#define GX_COLOR0A0 4
#define GX_PASSCLR 4
#define GX_PNMTX0 0
#define GX_PERSPECTIVE 0
#define GX_ORTHOGRAPHIC 1
#define GX_QUADS 0x80
#define GX_TRIANGLEFAN 0xa0
#define GX_LINES 0xa8
#define GX_LINESTRIP 0xb0
#define GX_TO_ZERO 2
#define GX_BM_NONE 0
#define GX_BM_BLEND 1
#define GX_BL_SRCALPHA 4
#define GX_BL_INVSRCALPHA 5
#define GX_LO_CLEAR 0

void *GX_Init(void *base, u32 size);
void GX_SetCopyClear(GXColor color, u32 zvalue);
void GX_SetViewport(f32 xo, f32 yo, f32 w, f32 h, f32 nearz, f32 farz);
f32 GX_GetYScaleFactor(u16 efbHeight, u16 xfbHeight);
u32 GX_SetDispCopyYScale(f32 yscale);
void GX_SetScissor(u32 xo, u32 yo, u32 w, u32 h);
void GX_SetDispCopySrc(u16 left, u16 top, u16 w, u16 h);
void GX_SetDispCopyDst(u16 w, u16 h);
void GX_SetCopyFilter(u8 aa, u8 sample_pattern[12][2], u8 vf, u8 vfilter[7]);
void GX_SetFieldMode(u8 field_mode, u8 half_aspect_ratio);
void GX_SetPixelFmt(u8 pix_fmt, u8 z_fmt);
void GX_SetCullMode(u8 mode);
void GX_CopyDisp(void *dest, u8 clear);
void GX_SetDispCopyGamma(u8 gamma);
void GX_ClearVtxDesc(void);
void GX_SetVtxDesc(u8 attr, u8 type);
void GX_SetVtxAttrFmt(u8 vtxfmt, u32 vtxattr, u32 comptype, u32 compsize, u32 frac);
void GX_SetNumChans(u8 num);
void GX_SetNumTexGens(u32 nr);
void GX_SetTevOrder(u8 tevstage, u8 texcoord, u32 texmap, u8 color);
void GX_SetTevOp(u8 tevstage, u8 mode);
void GX_LoadProjectionMtx(Mtx44 mt, u8 type);
void GX_LoadPosMtxImm(Mtx mt, u32 pnidx);
void GX_SetColorUpdate(u8 enable);
void GX_SetZMode(u8 enable, u8 func, u8 update_enable);
void GX_SetLineWidth(u8 width, u8 fmt);
void GX_SetBlendMode(u8 type, u8 src_fact, u8 dst_fact, u8 op);
void GX_Begin(u8 primitive, u8 vtxfmt, u16 vtxcnt);
void GX_End(void);
void GX_DrawDone(void);
void GX_Position3f32(f32 x, f32 y, f32 z);
void GX_Color4u8(u8 r, u8 g, u8 b, u8 a);

#endif
