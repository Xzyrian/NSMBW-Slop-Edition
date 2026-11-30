/* rt_retro.c - the retro characters: SMB1 Mario and SMB3 Mario (docs/RETRO_MARIO.md).
 *
 * A retro character is an ordinary NSMBW player (dAcPy_c): enemies, blocks, items, pipes,
 * doors and the other players treat it like any other player. Two things are different:
 *
 *  - Movement. In its normal movement states (walk, jump, fall, land, crouch, turn, swim) the
 *    player is moved by its own game's code instead of NSMBW's - SMB1 Mario by Super Mario Bros.'
 *    own routines run from its ROM (smb1_mario.c), SMB3 Mario by SMB3's Player_Control
 *    (smb3_physics.c): each frame that code gets the buttons and says how far to move; the player
 *    is moved by exactly that, NSMBW's collision runs as usual, and what it found (ground,
 *    ceiling, walls) is given back to it. Bounces off enemies and springs (NSMBW's setJump from
 *    outside the player's own update) become its stomps / spring launches. NSMBW moves it in
 *    every other state (pipes, doors, vines, damage, cutscenes...). The moves its game doesn't
 *    have are switched off: wall slide / wall jump, ground pound and the spin jump (the
 *    propeller suit still spins).
 *  - Looks. The 3D model is not drawn; instead one textured quad is drawn where the player is,
 *    with its game's own picture: SMB1 Mario's is what SMB1's PlayerGfxHandler puts in OAM that
 *    frame, drawn from the ROM's pattern table in its colours (smb1_mario.c); SMB3 Mario's is
 *    SMB3's Player_Frame from SMB3's graphics. It is drawn by a draw proc in the game's 3D scene
 *    (m3d::proc_c, like the game's own custom drawing), so the camera, depth and layering are
 *    the game's.
 *
 * Which players are retro: the ones whose player slot picked Retro Mario (SMB1) or (SMB3) in the
 * character select (rt_chars.c). Testing: settings.ini retro_mario = 1 (SMB1) / 3 (SMB3) makes
 * every Mario one.
 *
 * Hooks (hle_funcs.txt): dAcPy_c::executeMain, draw, setJump; daPlBase_c's speed/position
 * step (posMove for players); the wall slide check, setHipAttackAction, dAcPyKey_c::triggerShakeJump. */
#include "rt.h"
#include "mod_grow.h"                           /* (the module tables grown to MAX_PLAYERS: docs/MORE_PLAYERS.md) */
#include "smb3_stage.h"                         /* ../SMB3Disassembly/port */
#include "smb1_mario.h"
#include "smb3_physics.h"
#include "rt_powerup.h"
#include <math.h>
RT_STATE_FILE                                   /* (this file's variables are part of a save state: rt_state.c) */

/* ---- guest addresses (USA rev 2) ---- */
#define A_POS_MOVE_DELTA   0x8006CD00u   /* dBaseActor_c::posMove(mVec3_c&) */
#define A_TEST_FLAG        0x80056CF0u   /* daPlBase_c::testFlag(int) */
#define A_CLEAR_FLAG       0x80056CB0u   /* daPlBase_c::clearFlag(int) */
#define A_PROC_SETUP       0x80164FD0u   /* m3d::proc_c::setup(allocator (0: m3d's), u32 *size) */
#define A_LEAF_ENTRY       0x8016A0E0u   /* m3d::scnLeaf_c::entry() - draw this frame */
#define A_LEAF_FREE        0x8016A090u   /* m3d::scnLeaf_c::remove() */
#define A_LEAF_GETTYPE     0x8000F720u
#define A_GET_CAMERA_BY_ID 0x80164B20u   /* GetCameraByID(id) -> nw4r::g3d::CameraData* */
#define A_GET_CUR_CAMERA   0x80164B40u   /* GetCurrentCameraID() */
#define A_GET_CAMERA_MTX   0x802540B0u   /* nw4r::g3d::Camera::GetCameraMtx(MTX34*) */
#define A_G3D_INVALIDATE   0x8024D5E0u   /* nw4r::g3d::G3DState::Invalidate(flags) */
#define A_DISABLE_IND_TEX  0x80164F50u   /* m3d::DisableIndirectTexturing() */
#define G_GAME_MODE        0x8042A204u   /* 2: the title screen */
/* GX */
#define A_GXClearVtxDesc     0x801C4070u
#define A_GXSetVtxDesc       0x801C37C0u
#define A_GXSetVtxAttrFmt    0x801C40B0u
#define A_GXInitTexObj       0x801C6D90u
#define A_GXInitTexObjLOD    0x801C6FF0u
#define A_GXLoadTexObj       0x801C74C0u
#define A_GXSetNumChans      0x801C6AC0u
#define A_GXSetNumTexGens    0x801C4A20u
#define A_GXSetTexCoordGen2  0x801C47D0u
#define A_GXSetNumIndStages  0x801C8110u
#define A_GXSetTevDirect     0x801C8130u
#define A_GXSetNumTevStages  0x801C88F0u
#define A_GXSetTevOrder      0x801C8790u
#define A_GXSetTevOp         0x801C8250u
#define A_GXSetAlphaCompare  0x801C86C0u
#define A_GXSetBlendMode     0x801C8DC0u
#define A_GXSetZMode         0x801C8E70u
#define A_GXSetZCompLoc      0x801C8EB0u
#define A_GXSetCullMode      0x801C5860u
#define A_GXSetColorUpdate   0x801C8E10u
#define A_GXLoadPosMtxImm    0x801C9940u
#define A_GXSetCurrentMtx    0x801C9A60u
#define A_GXBegin            0x801C5570u

/* ---- player fields ---- */
#define PL_POS          0x0AC       /* mVec3_c mPos */
#define PL_SPEED        0x0E8       /* mVec3_c mSpeed */
#define PL_SPEED_F      0x10C       /* float mSpeedF */
#define PL_MAX_SPEED_F  0x110       /* float mMaxSpeedF (the ground step chases mSpeedF to it) */
#define PL_ACCEL_F      0x11C       /* float: how fast it does */
#define PL_DIRECTION    0x348       /* u8 mDirection: 0 right, 1 left */
#define PL_PLR_NO       0x38D       /* s8 mPlrNo */
#define PL_KEY          0xEA4       /* dAcPyKey_c mKey (+4 mDownButtons) */
#define PL_MODE         0x1090      /* PLAYER_MODE_e mPlayerMode */
#define PL_BG_CROSS1    0x10D4      /* u32 mNowBgCross1 */
#define PL_DEMO_MGR     0x1418      /* demo (cutscene) state manager */
#define PL_IS_DEMO      0x1460      /* bool m_isDemoMode */
#define PL_STATE_MGR    0x1464      /* state manager */
#define PL_TYPE         0x14D4      /* PLAYER_TYPE_e mPlayerType (dAcPy_c) */
enum { BGC_FOOT = 1 << 0, BGC_HEAD = 1 << 1, BGC_WALL = 1 << 2, BGC_WALL_TOUCH_L = 1 << 3, BGC_WALL_TOUCH_R = 1 << 4,
       BGC_WATER_SUBMERGED = 1 << 16 };
enum { KEY_DOWN = 1 << 0, KEY_UP = 1 << 1, KEY_RIGHT = 1 << 2, KEY_LEFT = 1 << 3, KEY_TWO = 1 << 8, KEY_ONE = 1 << 9,
       KEY_B = 1 << 10, KEY_A = 1 << 11 };
enum { MODE_SMALL, MODE_MUSHROOM, MODE_FIRE, MODE_MINI, MODE_PROPELLER, MODE_PENGUIN, MODE_ICE };
#define FLAG_NO_DRAW    188
#define VT_DACPY        0x80325420u /* dAcPy_c's vtable (vptr at +0x60) */         /* daPlBase_c flag: skip drawing this frame (damage blink) */

/* ---- our guest memory (past the module, below the renderer's texture limit) ---- */
#define RETRO_MEM       0x81900000u
#define RM_PROC         (RETRO_MEM + 0x0000)   /* 8 x 0x10: one draw proc per player */
#define RM_VTABLE       (RETRO_MEM + 0x0100)   /* the procs' vtable */
#define RM_CAMERA       (RETRO_MEM + 0x0200)   /* nw4r::g3d::Camera {CameraData*} */
#define RM_MTX          (RETRO_MEM + 0x0220)   /* MTX34 */
#define RM_VEC          (RETRO_MEM + 0x0260)   /* mVec3_c for posMove */
#define RM_TEX          (RETRO_MEM + 0x1000)   /* texture data (SMB1 Mario's pictures: S1_TEX) */
#define RM_TEX_END      (RETRO_MEM + 0x100000)
/* fake guest addresses of native functions (rt_register_native) */
#define N_PROC_DTOR     0x80003F00u
#define N_PROC_DRAW_OPA 0x80003F04u
#define N_PROC_DRAW_XLU 0x80003F08u

#define gcall rt_gcall
#define VFN(obj, off) R32(R32(obj) + (off))
static float RF(uint32_t a) { uint32_t u = R32(a); float f; memcpy(&f, &u, 4); return f; }
static void WF(uint32_t a, float f) { uint32_t u; memcpy(&u, &f, 4); W32(a, u); }
static uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

/* the pictures of a sprite drawn outside levels (msprite_t: world map, character select) */
enum { MP_IDLE, MP_WALK, MP_JUMP };

/* ================================================================== SMB3 Mario's sprites
 * Straight from SMB3's own graphics (the ROM built from SMB3Disassembly: out/smb3_rom.c), as
 * Player_Draw (prg029.asm) puts them together: a Player_Frame is six 8 x 16 sprites, three over
 * three (SPPF_Table; $F1 none), from the 1 KB pattern page Player_PUpRootPage[suit] +
 * Player_FramePageOff[frame]; when the lower row's first two patterns are the same, the middle
 * column is the left one mirrored (a symmetric picture). Each frame is drawn facing left (no
 * SPR_HFLIP) into a 32 x 32 cell with the Player's 16-wide body in the middle (Player_X at x 8),
 * so turning him round is mirroring the cell; colours from PowerUp_Palettes. Cells: 16 a row, 81
 * frames, one texture per suit and palette, made when first needed. */
extern const uint8_t smb3_rom[]; extern const uint32_t smb3_rom_size;
#define SM3_MEM         0x83800000u            /* (past the SMW stage's memory: smw_stage.c SW_MEM) */
#define SM3_TEXOBJ      (SM3_MEM + 0x0000)     /* GXTexObj per sheet (0x20 each) */
#define SM3_TEX         (SM3_MEM + 0x1000)
#define SM3_FRAMES      0x51
#define SM3_CELL        32
#define SM3_TW          (16 * SM3_CELL)
#define SM3_TH          (6 * SM3_CELL)
enum { PF3_DIE = 0x4B, PF3_INPIPE_SMALL = 0x32, PF3_INPIPE_BIG = 0x05, PF3_JUMPFALLSMALL = 0x40, PF3_JUMPBIG = 0x4F,
       PF3_JUMPRACCOON = 0x50, PF3_KICK_BIG = 0x2D };
static const uint8_t SPPF_Table[SM3_FRAMES][6] = {
    {0x01,0x03,0xF1,0x05,0x07,0x09}, {0x0B,0x0D,0xF1,0x0F,0x29,0x2B}, {0x2D,0x2F,0xF1,0x19,0x1B,0x1D}, {0x2D,0x2F,0xF1,0x19,0x1B,0x09},
    {0x21,0x21,0xF1,0x23,0x23,0xF1}, {0x25,0x25,0xF1,0x27,0x27,0xF1}, {0x01,0x03,0xF1,0x05,0x07,0xF1}, {0x31,0x33,0xF1,0x35,0x37,0x39},
    {0x01,0x03,0xF1,0x05,0x07,0x39}, {0x01,0x03,0xF1,0x05,0x07,0x09}, {0x01,0x03,0xF1,0x05,0x07,0x3B}, {0xF1,0xF1,0xF1,0x3D,0x3F,0xF1},
    {0x01,0x03,0xF1,0x05,0x07,0xF1}, {0x0B,0x0D,0xF1,0x0F,0x29,0xF1}, {0x2D,0x2F,0xF1,0x19,0x1B,0xF1}, {0x31,0x33,0xF1,0x35,0x37,0xF1},
    {0x09,0x2F,0xF1,0x1D,0x1F,0xF1}, {0x2D,0x2F,0xF1,0x39,0x3B,0xF1}, {0x31,0x31,0xF1,0x33,0x33,0xF1}, {0x35,0x35,0xF1,0x37,0x37,0xF1},
    {0x39,0x39,0xF1,0x3B,0x3B,0xF1}, {0x01,0x03,0xF1,0x05,0x07,0x09}, {0x0B,0x0D,0xF1,0x0F,0x29,0x2B}, {0x2D,0x2F,0xF1,0x19,0x1B,0x1D},
    {0x2D,0x2F,0xF1,0xA9,0xAB,0xF1}, {0x2D,0x2F,0xF1,0xA9,0xAD,0xF1}, {0x01,0x03,0x05,0x07,0x09,0x0B}, {0x0D,0x0F,0x39,0x3B,0x3D,0x3F},
    {0x19,0x1B,0x1D,0x1F,0x21,0x23}, {0x25,0x27,0x29,0x2B,0x2D,0x2F}, {0x31,0x33,0xF1,0x35,0x37,0xF1}, {0x25,0x29,0x2D,0x33,0x37,0x0D},
    {0x25,0x29,0x2D,0x33,0x37,0x0F}, {0x19,0x1D,0x21,0x1B,0x1F,0x23}, {0x25,0x29,0x2D,0x27,0x2B,0x2F}, {0x25,0x29,0x2D,0x33,0x37,0x3B},
    {0x01,0x01,0xF1,0x03,0x03,0xF1}, {0x05,0x05,0xF1,0x07,0x07,0xF1}, {0x09,0x09,0xF1,0x0B,0x0B,0xF1}, {0x31,0x33,0xF1,0x35,0x37,0xF1},
    {0x31,0x35,0xF1,0x39,0x3D,0xF1}, {0x01,0x03,0xF1,0x05,0x07,0x09}, {0x01,0x03,0xF1,0x0B,0x0D,0x0F}, {0x01,0x03,0xF1,0x21,0x23,0x25},
    {0x31,0x33,0xF1,0x35,0x37,0xF1}, {0x27,0x19,0xF1,0x1D,0x1F,0xF1}, {0xF1,0xF1,0xF1,0x35,0x37,0xF1}, {0xF1,0xF1,0xF1,0x31,0x33,0xF1},
    {0x29,0x2B,0xF1,0x2D,0x2F,0xF1}, {0x39,0x3B,0xF1,0x3D,0x3F,0xF1}, {0xF1,0xF1,0xF1,0x2F,0x2F,0xF1}, {0xF1,0xF1,0xF1,0x2B,0x2D,0xF1},
    {0x29,0x2B,0xF1,0x0D,0x0F,0x27}, {0x29,0x2B,0xF1,0x09,0x0B,0x25}, {0x29,0x2B,0xF1,0x01,0x03,0x3F}, {0x29,0x2B,0xF1,0x01,0x03,0x05},
    {0x29,0x2B,0xF1,0x01,0x03,0x07}, {0x29,0x2B,0xF1,0x31,0x33,0x3D}, {0x29,0x2B,0xF1,0x35,0x37,0x3D}, {0x29,0x2B,0xF1,0x39,0x3B,0x3D},
    {0x29,0x2B,0xF1,0x0D,0x1F,0x25}, {0x29,0x2B,0xF1,0x0D,0x2D,0x2F}, {0xF1,0xF1,0xF1,0x05,0x07,0xF1}, {0xF1,0xF1,0xF1,0x01,0x03,0xF1},
    {0xF1,0xF1,0xF1,0x19,0x1B,0xF1}, {0xF1,0xF1,0xF1,0x21,0x23,0xF1}, {0xF1,0xF1,0xF1,0x1D,0x1F,0xF1}, {0x05,0x07,0xF1,0xA9,0xAB,0xF1},
    {0x05,0x07,0xF1,0xA9,0xAD,0xF1}, {0x29,0x2B,0xF1,0x01,0x03,0x05}, {0xF1,0xF1,0xF1,0x25,0x27,0xF1}, {0xF1,0xF1,0xF1,0x29,0x2B,0xF1},
    {0xF1,0xF1,0xF1,0x29,0x2F,0xF1}, {0xF1,0xF1,0xF1,0x25,0x2D,0xF1}, {0xF1,0xF1,0xF1,0x09,0x0B,0xF1}, {0xF1,0xF1,0xF1,0x0D,0x0D,0xF1},
    {0xF1,0xF1,0xF1,0x31,0x33,0xF1}, {0xF1,0xF1,0xF1,0x35,0x37,0xF1}, {0xF1,0xF1,0xF1,0x0F,0x3F,0xF1}, {0x19,0x1B,0xF1,0x1D,0x21,0xF1},
    {0x19,0x1B,0xF1,0x1D,0x21,0x23} };
static const uint8_t Player_FramePageOff[SM3_FRAMES] = {
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,
    2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3, 3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3, 3 };
static const uint8_t Player_PUpRootPage[SMB3_SUITS] = {0x50, 0x54, 0x54, 0x00, 0x50, 0x40, 0x44};
/* PowerUp_Palettes (colours 1-3 of sprite palette 0): Mario's for small / big / leaf, then fire,
   frog, tanooki, hammer; an Ice Flower Mario (NSMBW's) has no SMB3 colours - ours: light blue, blue */
enum { SM3P_MARIO, SM3P_FIRE, SM3P_FROG, SM3P_TANOOKI, SM3P_HAMMER, SM3P_ICE, SM3P_COUNT };
static const uint8_t SM3_PAL[SM3P_COUNT][3] = {{0x16, 0x36, 0x0F}, {0x27, 0x36, 0x16}, {0x2A, 0x36, 0x0F}, {0x17, 0x36, 0x0F}, {0x30, 0x27, 0x0F}, {0x31, 0x36, 0x11}};
static const uint8_t NES_RGB3[64][3] = {   /* (the palette nes_ppu.c draws SMB3 with) */
    {84,84,84},{0,30,116},{8,16,144},{48,0,136},{68,0,100},{92,0,48},{84,4,0},{60,24,0},{32,42,0},{8,58,0},{0,64,0},{0,60,0},{0,50,60},{0,0,0},{0,0,0},{0,0,0},
    {152,150,152},{8,76,196},{48,50,236},{92,30,228},{136,20,176},{160,20,100},{152,34,32},{120,60,0},{84,90,0},{40,114,0},{8,124,0},{0,118,40},{0,102,120},{0,0,0},{0,0,0},{0,0,0},
    {236,238,236},{76,154,236},{120,124,236},{176,98,236},{228,84,236},{236,88,180},{236,106,100},{212,136,32},{160,170,0},{116,196,0},{76,208,32},{56,204,108},{56,180,204},{60,60,60},{0,0,0},{0,0,0},
    {236,238,236},{168,204,236},{188,188,236},{212,178,236},{236,174,236},{236,174,212},{236,180,176},{228,196,144},{204,210,120},{180,222,120},{168,226,144},{152,226,180},{160,214,228},{160,162,160},{0,0,0},{0,0,0}};
typedef struct { int state; uint32_t tex; } sm3sheet_t;
static sm3sheet_t sm3_sheets[SMB3_SUITS][SM3P_COUNT];
static uint32_t sm3_tex_next = SM3_TEX;
/* an 8 x 8 tile of a 1 KB page into the cell at (x, y), maybe mirrored */
static void sm3_tile(uint32_t *cell, int x, int y, const uint8_t *page, int tile, int hflip, const uint32_t *col) {
    const uint8_t *t = page + tile * 16;
    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
        int b = hflip ? c : 7 - c, v = ((t[r] >> b) & 1) | ((t[r + 8] >> b) & 1) << 1;
        int px = x + c, py = y + r;
        if (v && px >= 0 && px < SM3_CELL && py >= 0 && py < SM3_CELL) cell[py * SM3_TW + px] = col[v];
    }
}
static sm3sheet_t *sm3_sheet(int suit, int pal) {
    if (suit < 0 || suit >= SMB3_SUITS || pal < 0 || pal >= SM3P_COUNT) return NULL;
    sm3sheet_t *sh = &sm3_sheets[suit][pal];
    if (sh->state) return sh->state > 0 ? sh : NULL;
    sh->state = -1;
    uint32_t prg = (uint32_t)smb3_rom[4] * 16384u, chr0 = 16 + prg, nchr = (uint32_t)smb3_rom[5] * 8192u;
    if (smb3_rom_size < chr0 + nchr || !nchr) { rt_log("retro", "SMB3 Mario: no SMB3 graphics in the ROM"); return NULL; }
    uint32_t bytes = SM3_TW * SM3_TH * 4;
    if (sm3_tex_next + bytes > SM3_MEM + 0x400000u) { rt_log("retro", "SMB3 Mario: out of texture memory"); return NULL; }
    uint32_t col[4] = {0};
    for (int i = 0; i < 3; i++) { const uint8_t *c = NES_RGB3[SM3_PAL[pal][i] & 0x3F]; col[i + 1] = 0xFF000000u | (uint32_t)c[0] << 16 | c[1] << 8 | c[2]; }
    uint32_t *img = calloc((size_t)SM3_TW * SM3_TH, 4);
    for (int f = 0; f < SM3_FRAMES; f++) {
        uint32_t page = (uint32_t)Player_PUpRootPage[suit] + Player_FramePageOff[f];
        if (chr0 + page * 1024u + 1024u > smb3_rom_size) continue;
        const uint8_t *pg = smb3_rom + chr0 + page * 1024u;
        uint32_t *cell = img + (f / 16) * SM3_CELL * SM3_TW + (f % 16) * SM3_CELL;
        const uint8_t *pt = SPPF_Table[f];
        int mirror = pt[3] == pt[4];
        for (int row = 0; row < 2; row++) for (int c = 0; c < 3; c++) {
            int p = pt[row * 3 + c];
            int x = 8 + c * 8, y = row * 16;
            if (f == PF3_KICK_BIG && row == 0 && c == 2) { p = 0x1B; x = 0; y = 16; }   /* (the kick's foot: down a row, left of the body) */
            if (p == 0xF1 || (p & 0xFE) * 16 + 32 > 1024) continue;        /* (none; the Kuribo's shoe's, from another page) */
            int hf = mirror && c == 1;
            sm3_tile(cell, x, y, pg, p & 0xFE, hf, col);
            sm3_tile(cell, x, y + 8, pg, (p & 0xFE) + 1, hf, col);
        }
    }
    /* GX RGBA8 */
    uint8_t *dst = G(sm3_tex_next);
    for (int ty = 0; ty < SM3_TH; ty += 4) for (int tx = 0; tx < SM3_TW; tx += 4) {
        for (int i = 0; i < 16; i++) {
            uint32_t c = img[(ty + (i >> 2)) * SM3_TW + tx + (i & 3)];
            dst[i * 2] = (uint8_t)(c >> 24); dst[i * 2 + 1] = (uint8_t)(c >> 16);
            dst[32 + i * 2] = (uint8_t)(c >> 8); dst[32 + i * 2 + 1] = (uint8_t)c;
        }
        dst += 64;
    }
    {   const char *dd = getenv("RT_RETRO_DUMP_SHEETS");               /* testing: the sheet as a .ppm (transparent: magenta) */
        if (dd) { char pp[1300]; snprintf(pp, sizeof pp, "%s/smb3_suit%d_pal%d.ppm", dd, suit, pal); FILE *o = fopen(pp, "wb");
            if (o) { fprintf(o, "P6\n%d %d\n255\n", SM3_TW, SM3_TH); for (int i = 0; i < SM3_TW * SM3_TH; i++) { uint32_t c = img[i];
                uint8_t px3[3] = {(c >> 24) ? (uint8_t)(c >> 16) : 255, (c >> 24) ? (uint8_t)(c >> 8) : 0, (c >> 24) ? (uint8_t)c : 255}; fwrite(px3, 1, 3, o); } fclose(o); } } }
    free(img);
    sh->tex = sm3_tex_next; sm3_tex_next += (bytes + 31) & ~31u;
    sh->state = 1;
    rt_log("retro", "SMB3 Mario: suit %d's sprites (palette %d) from the ROM's pattern pages $%02X-$%02X", suit, pal, Player_PUpRootPage[suit], Player_PUpRootPage[suit] + 3);
    return sh;
}
/* NSMBW's power-up -> SMB3's suit (and its colours) */
static int smb3_suit_of(int mode, int *pal) {
    int suit, p = SM3P_MARIO;
    switch (mode) {
    case PU_SMALL: case PU_MINI: suit = SMB3_SMALL; break;
    case PU_FIRE: suit = SMB3_FIRE; p = SM3P_FIRE; break;
    case PU_ICE: suit = SMB3_FIRE; p = SM3P_ICE; break;         /* (no Ice Flower in SMB3: the Fire Mario sprites in ice colours) */
    case PU_RACCOON: suit = SMB3_LEAF; break;
    case PU_FROG: suit = SMB3_FROG; p = SM3P_FROG; break;
    default: suit = SMB3_BIG; break;                             /* (Super; Propeller, Penguin: no SMB3 suit - Big's) */
    }
    if (pal) *pal = p;
    return suit;
}

/* ================================================================== SMB1 Mario's pictures
 * smb1_mario.c's pictures - SMB1's own sprites as its PlayerGfxHandler put them in OAM that
 * frame, in its colours - each a 32 x 32 RGBA8 texture; a picture seen again is the texture it
 * had (128 kept, the least recently drawn one made over). */
#define S1_CACHE        128
#define S1_TEX          RM_TEX                          /* 4 KB each */
#define S1_TEXOBJ       (RETRO_MEM + 0x90000)           /* GXTexObj each (0x20) */
static struct { uint64_t hash, used; } s1c[S1_CACHE];
static uint64_t s1_use;
static int smb1_texture(const smb1_picture *p) {
    if (!p->hash) return -1;
    int k = -1, old = 0;
    for (int i = 0; i < S1_CACHE; i++) { if (s1c[i].hash == p->hash) { k = i; break; } if (s1c[i].used < s1c[old].used) old = i; }
    if (k < 0) {
        k = old; s1c[k].hash = p->hash;
        uint32_t col[16] = {0};
        for (int i = 0; i < 16; i++) if (i & 3) { const uint8_t *c = NES_RGB3[p->colours[i] & 0x3F]; col[i] = 0xFF000000u | (uint32_t)c[0] << 16 | c[1] << 8 | c[2]; }
        uint8_t *dst = G(S1_TEX + (uint32_t)k * 4096u);
        for (int ty = 0; ty < 32; ty += 4) for (int tx = 0; tx < 32; tx += 4) {        /* (GX RGBA8: 4 x 4 tiles, AR then GB) */
            for (int i = 0; i < 16; i++) {
                uint32_t c = col[p->px[(ty + (i >> 2)) * 32 + tx + (i & 3)] & 15];
                dst[i * 2] = (uint8_t)(c >> 24); dst[i * 2 + 1] = (uint8_t)(c >> 16);
                dst[32 + i * 2] = (uint8_t)(c >> 8); dst[32 + i * 2 + 1] = (uint8_t)c;
            }
            dst += 64;
        }
    }
    s1c[k].used = ++s1_use;
    return k;
}

/* ================================================================== per player */
enum { STYLE_SMB1 = 1, STYLE_SMB3 = 4 };       /* (rt_chars.c) */
typedef struct {
    uint32_t actor, uid;             /* the dAcPy_c this is for (0: none), its fBase_c unique ID */
    int style;                       /* STYLE_SMB1 / STYLE_SMB3 */
    smb3_player s3;                  /* (SMB3) */
    int s3_dir_frames;               /* (SMB3, NSMBW-moved states) the picture's own counter */
    int suit3, pal3, flip3;          /* (SMB3) the sprites' suit and colours, Player_FlipBits */
    smb1_mario m1;                   /* (SMB1) his NES RAM: SMB1's own routines run on it (smb1_mario.c) */
    smb1_picture pic;                /* (SMB1) this frame's picture */
    int controlled;                  /* moved by its game's code this frame */
    int was_controlled;
    int in_execute;                  /* inside its executeMain (setJump calls are its own) */
    int ext_jump; float ext_jump_speed;
    float move_x0, move_dx;          /* this frame's move: x before, how far its code asked */
    int ground_step;                 /* moved by NSMBW's ground step this frame (slopes: less x) */
    int frame;                       /* (SMB3) the picture: Player_Frame */
    int anim_t;                      /* (NSMBW-moved states) walk cycle */
    uint32_t proc;                   /* its m3d::proc_c */
    int draw_pending, draw_on_top;   /* draw_on_top: in the translucent pass, over everything (goal) */
    struct {                         /* the goal pole, SMB1 style (goal_step) */
        int phase, t, slide_frames, hidden;
        float pole_x, castle_x, x, y, end_y;
        uint8_t dummy;
        smb1_mario m;                /* (his RAM for the walk to the castle) */
    } goal;
    struct { int on, side, timer; float cx; } vine;   /* on a vine: left (0) / right (1) of it */
    int bump_t, bump_sound;          /* head hit a block: frames left to hear what it did; what it did */
    uint64_t obj_sound_frame;        /* a coin / item / brick sound of its own this frame (a block it hit) */
    int was_dead, last_mode, age;
} retro_t;
static retro_t R[8];
static ppc_context *draw_ctx;

/* is this player a retro character? Its player slot picked Retro Mario (SMB1) in the character
   select (rt_chars.c); or, for testing, settings.ini retro_mario = 1 makes every Mario one. */
static retro_t *retro_of(uint32_t pl) {
    if (!pl) return NULL;
    if (R32(pl + 0x60) != VT_DACPY) return NULL;                        /* a player (not Yoshi) */
    if (R32(G_GAME_MODE) == 2) return NULL;                             /* (title screen: 3D characters) */
    int n = (int8_t)R8(pl + PL_PLR_NO);
    if (n < 0 || n >= 8) return NULL;
    int style = chars_style_of_player(n);
    if (style != STYLE_SMB1 && style != STYLE_SMB3) {
        if (!(rt_setting("retro_mario", 0) && R32(pl + PL_TYPE) == 0)) return NULL;
        style = rt_setting("retro_mario", 0) == 3 ? STYLE_SMB3 : STYLE_SMB1;   /* (testing: retro_mario = 3 - SMB3's) */
    }
    if (style == STYLE_SMB1 && !smb1m_available()) {                    /* (no SMB1 ROM in this build: NSMBW's Mario) */
        static int said; if (!said++) rt_log("retro", "no SMB1 ROM (../SMB1Disassembly/SMBBase.nes when built): SMB1 Mario plays as NSMBW's Mario");
        return NULL;
    }
    retro_t *r = &R[n];
    if (r->actor != pl || r->uid != R32(pl) || r->style != style) {
        /* a new player actor (new level / area: the old draw proc went with the scene's heap) */
        memset(r, 0, sizeof *r);
        r->actor = pl; r->uid = R32(pl);
        int mode = (int)R32(pl + PL_MODE);
        r->last_mode = mode;
        r->style = style;
        smb1m_init(&r->m1, mode == MODE_SMALL || mode == MODE_MINI, R8(pl + PL_DIRECTION) != 0);
        smb3p_init(&r->s3, smb3_suit_of(mode, NULL), R8(pl + PL_DIRECTION) != 0);
        rt_log("retro", "player %d (%08X) is %s Mario", n, pl, style == STYLE_SMB3 ? "SMB3" : "SMB1");
        if (style == STYLE_SMB1) {                                      /* (SMB1's sounds rendered now, not mid-jump) */
            static int pre; static const char *const S[] = {"smb1_sfx_1_01", "smb1_sfx_1_80", "smb1_sfx_1_02", "smb1_sfx_1_04", "smb1_sfx_1_10",
                "smb1_sfx_1_20", "smb1_sfx_2_01", "smb1_sfx_2_02", "smb1_sfx_2_20", "smb1_sfx_2_40", "smb1_sfx_3_01", "smb1_sfx_3_80", "smb1_mus_01", NULL};
            if (!pre++) for (int i = 0; S[i]; i++) sfx_preload("@smb1", S[i]);
        }
    }
    return r;
}
int retro_is_player(uint32_t pl) { return retro_of(pl) != NULL; }   /* (a Retro Mario player: ../SMB3Disassembly/port/smb3_stage.c leaves its size alone) */
int retro_style_of_player(uint32_t pl) { retro_t *r = retro_of(pl); return r ? r->style : 0; }   /* (STYLE_SMB1 1 / STYLE_SMB3 4, 0 not retro: smb3_stage.c - what the character's game allows) */

static const char *state_name(ppc_context *ctx, uint8_t *base, uint32_t mgr) {
    static char s[64];
    uint32_t st = gcall(ctx, base, VFN(mgr, 0x28), 1, mgr), np = st ? R32(st + 4) : 0;
    s[0] = 0;
    if (np < 0x80000000u || np >= 0x81900000u) return s;
    char full[128]; int i;
    for (i = 0; i < 127 && R8(np + i); i++) full[i] = (char)R8(np + i);
    full[i] = 0;
    const char *u = strstr(full, "StateID_");
    snprintf(s, sizeof s, "%s", u ? u + 8 : full);
    return s;
}
/* (smb3_stage_enemies.inc: a player sliding down a slope - NSMBW's Slip, the Penguin's slide - is
   SMB3's Player_Slide, issue #40) */
/* (smb3_stage.c, a level that starts sliding: LevelInit_StartSliding for SMB3 Mario - INC Player_Slide
   unless his suit can't slide, PowerUp_Ability bit 1: the Frog and Hammer suits) - 1 if he does */
int rt_retro_smb3_start_slide(uint32_t pl) {
    retro_t *r = retro_of(pl);
    if (!r || r->style != STYLE_SMB3 || r->s3.Player_Suit == 4 || r->s3.Player_Suit == 6) return 0;
    if (!r->controlled || r->s3.Player_InAir) return -1;               /* (his own code not running yet - the level's entrance - or his own landing a frame after NSMBW's) */                                   /* (his own landing comes a frame after NSMBW's: in the air the slide would end at once - again next frame) */
    if (!r->s3.Player_Slide) r->s3.Player_Slide = 1;
    return 1;
}
int rt_player_sliding(ppc_context *ctx, uint8_t *base, uint32_t pl) {
    {   retro_t *r = retro_of(pl); if (r && r->style == STYLE_SMB3) return r->s3.Player_Slide != 0; }   /* (SMB3 Mario: his own Player_Slide, issue #75) */
    const char *s = state_name(ctx, base, pl + PL_STATE_MGR);
    return !strcmp(s, "Slip") || !strcmp(s, "PenguinSlide");
}
/* the state's name (dAcPy_c's state manager): for SMB3's objects, which NSMBW action a player is in (issue #55) */
const char *rt_player_state(ppc_context *ctx, uint8_t *base, uint32_t pl) { return state_name(ctx, base, pl + PL_STATE_MGR); }
static int movement_state(const char *st) {
    static const char *list[] = {"Walk", "Jump", "Fall", "Land", "Crouch", "SitJump", "Turn", "Swim", NULL};
    for (int i = 0; list[i]; i++) if (!strcmp(st, list[i])) return 1;
    return 0;
}

/* ---- testing: RT_RETRO_SCRIPT="R:60 RB:30 RBA:20 :40 ..." presses buttons from the first frame
   the retro player can move (R/L/U/D directions, A jump (2), B run (1); n frames each), through
   the emulated remote like the keyboard. RT_RETRO_EXIT=n quits n frames after the script. */
uint32_t g_retro_test_buttons;
static void test_script_step(void) {
    static const char *spec; static int init, tok_left, done_frames; static char buf[1024], *save, *tok;
    if (!init) { init = 1; spec = getenv("RT_RETRO_SCRIPT"); if (spec) { snprintf(buf, sizeof buf, "%s", spec); tok = strtok_r(buf, " ", &save); tok_left = -1; } }
    if (!spec) return;
    while (tok && tok_left == 0) { tok = strtok_r(NULL, " ", &save); tok_left = -1; }
    if (!tok) {
        g_retro_test_buttons = 0;
        const char *ex = getenv("RT_RETRO_EXIT");
        if (ex && ++done_frames > atoi(ex)) { rt_log("retro", "test script done"); exit(0); }
        return;
    }
    if (tok_left < 0) { const char *c = strchr(tok, ':'); tok_left = c ? atoi(c + 1) : 1; }
    uint32_t b = 0;
    for (const char *k = tok; *k && *k != ':'; k++)
        b |= *k == 'R' ? 0x0004 : *k == 'L' ? 0x0008 : *k == 'U' ? 0x0002 : *k == 'D' ? 0x0001 : *k == 'A' ? 0x0100 : *k == 'B' ? 0x0200 : 0;
    g_retro_test_buttons = b;
    tok_left--;
}

/* ================================================================== movement */
static uint8_t smb1_buttons(uint32_t pl) {
    uint16_t k = R16(pl + PL_KEY + 4);                                  /* mDownButtons */
    uint8_t b = 0;
    if (k & (KEY_TWO | KEY_A)) b |= SMB1_A;
    if (k & (KEY_ONE | KEY_B)) b |= SMB1_B;
    if (k & KEY_UP) b |= SMB1_UP;
    if (k & KEY_DOWN) b |= SMB1_DOWN;
    if ((k & KEY_LEFT) && !(k & KEY_RIGHT)) b |= SMB1_LEFT;
    if ((k & KEY_RIGHT) && !(k & KEY_LEFT)) b |= SMB1_RIGHT;
    return b;
}

/* ---- a retro character's sounds: its own game's, as the build renders them from that game's
   sound engine. SMB1 Mario's: SMB1's SoundEngine run on the ROM (smb1_mario.c, rt_sfx.c "@smb1":
   smb1_sfx_<queue>_<bit>, queue 1 Square1SoundQueue, 2 Square2SoundQueue, 3 NoiseSoundQueue;
   smb1_mus_<bit> EventMusicQueue). SMB3 Mario's: <game>/sound/smb3/smb3_sfx_<queue>_<bit>.rwav
   (SMB3Disassembly/port/smb3_sound.c): Sound_QPlayer 2, Sound_QLevel1 3, Sound_QLevel2 4 ---- */
static void rsfx(const retro_t *r, const char *name) {
    if (r->style != STYLE_SMB3) {
        static const struct { const char *n, *f; } M1[] = {
            {"jump", "smb1_sfx_1_01"}, {"jumpsmall", "smb1_sfx_1_80"}, {"bump", "smb1_sfx_1_02"}, {"stompswim", "smb1_sfx_1_04"},
            {"kick", "smb1_sfx_1_08"}, {"pipepowerdown", "smb1_sfx_1_10"}, {"fireball", "smb1_sfx_1_20"}, {"flagpole", "smb1_sfx_1_40"},
            {"coin", "smb1_sfx_2_01"}, {"item", "smb1_sfx_2_02"}, {"vine", "smb1_sfx_2_04"}, {"powerup", "smb1_sfx_2_20"},
            {"1up", "smb1_sfx_2_40"}, {"brick", "smb1_sfx_3_01"}, {"skid", "smb1_sfx_3_80"}, {"death", "smb1_mus_01"}, {NULL, NULL} };
        for (int i = 0; M1[i].n; i++) if (!strcmp(M1[i].n, name)) { sfx_play("@smb1", M1[i].f); return; }
        return;
    }
    static const struct { const char *n, *f; } M[] = {
        {"jump", "smb3_sfx_2_01"}, {"jumpsmall", "smb3_sfx_2_01"}, {"bump", "smb3_sfx_2_02"}, {"stompswim", "smb3_sfx_2_04"},
        {"kick", "smb3_sfx_2_08"}, {"pipepowerdown", "smb3_sfx_2_10"}, {"fireball", "smb3_sfx_2_20"}, {"power", "smb3_sfx_2_40"},
        {"frog", "smb3_sfx_2_80"}, {"coin", "smb3_sfx_3_01"}, {"item", "smb3_sfx_3_02"}, {"powerup", "smb3_sfx_3_20"},
        {"1up", "smb3_sfx_3_40"}, {"poof", "smb3_sfx_3_80"}, {"tailwag", "smb3_sfx_3_B0"}, {"brick", "smb3_sfx_4_01"}, {"skid", "smb3_sfx_4_80"},
        {NULL, NULL} };
    for (int i = 0; M[i].n; i++) if (!strcmp(M[i].n, name)) { if (!strcmp(name, "power")) sfx_play_ifidle("@smb3", M[i].f); else sfx_play("@smb3", M[i].f); return; }
}
/* what SMB1's routines put in the sound queues (the skid rings on while it is set each frame) */
static void smb1_sounds(retro_t *r) {
    char nm[4][24]; int n = smb1m_take_sounds(&r->m1, nm, 4);
    for (int i = 0; i < n; i++) { if (!strcmp(nm[i], "smb1_sfx_3_80")) sfx_play_ifidle("@smb1", nm[i]); else sfx_play("@smb1", nm[i]); }
}
static uint8_t *S1(retro_t *r, const char *what) { static uint8_t none; uint8_t *p = smb1m_ram(&r->m1, what); return p ? p : &none; }

/* ---- SMB3 Mario: SMB3's Player_Control (smb3_physics.c) moves him, as smb1's below ---- */
#define PL_CARRY        10872               /* (the actor carried: smb3_stage.c) */
#define PL_STAR_TIMER   0x1070
static uint8_t smb3_buttons(uint32_t pl) {
    uint16_t k = R16(pl + PL_KEY + 4);
    uint8_t b = 0;
    if (k & (KEY_TWO | KEY_A)) b |= SMB3_A;
    if (k & (KEY_ONE | KEY_B)) b |= SMB3_B;
    if (k & KEY_UP) b |= SMB3_UP;
    if (k & KEY_DOWN) b |= SMB3_DOWN;
    if ((k & KEY_LEFT) && !(k & KEY_RIGHT)) b |= SMB3_LEFT;
    if ((k & KEY_RIGHT) && !(k & KEY_LEFT)) b |= SMB3_RIGHT;
    return b;
}
static void smb3_move(ppc_context *ctx, uint8_t *base, retro_t *r, uint32_t pl) {
    smb3_player *p = &r->s3;
    int mode = (int)R32(pl + PL_MODE);
    p->Player_Suit = (uint8_t)smb3_suit_of(mode, NULL);
    uint32_t bg = R32(pl + PL_BG_CROSS1);
    const char *st = state_name(ctx, base, pl + PL_STATE_MGR);
    int swim = !strcmp(st, "Swim");
    if (p->Player_InWater != swim) { p->Player_InWater = (uint8_t)swim; if (swim && !p->Player_InAir) p->Player_InAir = 1; }
    p->WaterSurface = swim && !(bg & BGC_WATER_SUBMERGED);
    p->slope_eff = 0;                                                   /* (the slope under him: NSMBW's foot angle, dBc_c::getSakaAngle - 65536 a turn; SMB3's
                                                                           45-degree slopes push 3, its 1:2 ones (26.6 degrees) 2, flat under 7 degrees: issue #75) */
    if (bg & BGC_FOOT) {
        int a = (int16_t)gcall(ctx, base, 0x800708C0u, 2, pl + 492, 0), m = a < 0 ? -a : a;
        if (m >= 1277) { int k = m >= 6517 ? 3 : 2; p->slope_eff = (int8_t)(a < 0 ? k : -k); }   /* (y up: a negative angle goes down to the right - pushed right) */
    }
    p->Player_IsHolding = R32(pl + PL_CARRY) != 0;
    p->Player_StarInv = (int)R32(pl + PL_STAR_TIMER) > 0;
    if (!r->was_controlled) {
        /* taking over from NSMBW's movement: its speeds carried over */
        float sf = RF(pl + PL_SPEED_F); int xs = (int)lrintf(sf * 16.0f);
        if (xs > 0x40) xs = 0x40; if (xs < -0x40) xs = -0x40;
        p->Player_XVel = (uint8_t)(int8_t)xs;
        float vy = RF(pl + PL_SPEED + 4); int ys = (int)lrintf(-vy * 16.0f);
        if (ys > 0x40) ys = 0x40; if (ys < -0x7F) ys = -0x7F;
        p->Player_InAir = !(bg & BGC_FOOT) || swim;
        p->Player_YVel = p->Player_InAir ? (uint8_t)(int8_t)ys : 0;
        p->Player_FlipBits = R8(pl + PL_DIRECTION) ? 0 : SMB3_HFLIP;
    }
    if (r->ext_jump) {                                                  /* bounced by an enemy / a spring (NSMBW's setJump from outside) */
        if (r->ext_jump_speed > 5.0f) { int v = -(int)lrintf(r->ext_jump_speed * 16.0f); smb3p_launch(p, v < -0x7F ? -0x7F : v); }
        else { smb3p_stomp(p); rsfx(r, "stompswim"); }                  /* (PRG000_D2B4: -$40, the squish) */
        r->ext_jump = 0;
    }
    int air0 = p->Player_InAir;
    smb3_motion m;
    smb3p_frame(p, smb3_buttons(pl), &m);
    if (p->jumped) rsfx(r, "jump");
    if (p->swam) rsfx(r, "stompswim");
    if (p->tailwag || p->tailattack) rsfx(r, "tailwag");
    if (p->frog_hop) rsfx(r, "frog");
    if (p->skid && !(p->Counter_1 & 7)) rsfx(r, "skid");
    if (p->Player_Power == 0x7F || p->Player_FlyTime) rsfx(r, "power");   /* (SND_PLAYERPOWER: set each frame while the meter is full or he flies - it rings on) */
    /* SMB3 moves in whole pixels with a fraction kept; the player is moved by the velocity (the
       same on average, smooth against NSMBW's camera) */
    r->move_x0 = RF(pl + PL_POS); r->move_dx = m.dx;
    if (!air0 && !p->Player_InAir && !swim) {
        WF(pl + PL_SPEED_F, m.dx); WF(pl + PL_MAX_SPEED_F, m.dx); WF(pl + PL_ACCEL_F, 1000.0f);   /* (on the ground NSMBW's own step: slopes, moving floors) */
        orig_fn_80056E40(ctx, base);
        r->ground_step = 1;
    } else {
        float dy = -m.dy;                                                /* (SMB3: y down) */
        WF(RM_VEC, m.dx); WF(RM_VEC + 4, dy); WF(RM_VEC + 8, 0.0f);
        gcall(ctx, base, A_POS_MOVE_DELTA, 2, pl, RM_VEC);
        WF(pl + PL_SPEED, m.dx); WF(pl + PL_SPEED + 4, dy); WF(pl + PL_SPEED_F, m.dx);
        r->ground_step = 0;
    }
    W8(pl + PL_DIRECTION, (p->Player_FlipBits & SMB3_HFLIP) ? 0 : 1);
    r->controlled = 1;
}

/* daPlBase_c's per-frame speed and position step (called from executeMain between the state's
   execute and the collision check). */
void hle_fn_80056E40(ppc_context *ctx, uint8_t *base) {
    uint32_t pl = ctx->r[3];
    retro_t *r = retro_of(pl);
    if (r) r->controlled = 0;
    if (!r || R8(pl + PL_IS_DEMO) || !movement_state(state_name(ctx, base, pl + PL_STATE_MGR))) {
        orig_fn_80056E40(ctx, base);
        return;
    }
    if (r->style == STYLE_SMB3) { smb3_move(ctx, base, r, pl); return; }
    smb1_mario *m = &r->m1;
    uint32_t bg = R32(pl + PL_BG_CROSS1);
    const char *st = state_name(ctx, base, pl + PL_STATE_MGR);
    int swim = !strcmp(st, "Swim"), water_top = swim && !(bg & BGC_WATER_SUBMERGED);
    if (!r->was_controlled) {
        /* taking over from NSMBW's movement: its speeds carried over */
        float sf = RF(pl + PL_SPEED_F);
        int xs = (int)lrintf(sf * 16.0f); if (xs > 0x28) xs = 0x28; if (xs < -0x28) xs = -0x28;
        *S1(r, "Player_X_Speed") = (uint8_t)xs; *S1(r, "Player_X_MoveForce") = 0;
        *S1(r, "Player_XSpeedAbsolute") = (uint8_t)(xs < 0 ? -xs : xs);
        *S1(r, "PlayerFacingDir") = R8(pl + PL_DIRECTION) ? SMB1_FACE_LEFT : SMB1_FACE_RIGHT;
        if (xs) *S1(r, "Player_MovingDir") = xs < 0 ? SMB1_FACE_LEFT : SMB1_FACE_RIGHT;
        float vy = RF(pl + PL_SPEED + 4);
        *S1(r, "Player_Y_Speed") = (uint8_t)(int8_t)(vy > 4 ? -4 : vy < -4 ? 4 : -(int)lrintf(vy));
        *S1(r, "Player_Y_MoveForce") = 0;
        *S1(r, "Player_State") = (bg & BGC_FOOT) ? SMB1_ON_GROUND : swim ? SMB1_JUMP_SWIM : SMB1_FALLING;
    }
    if (r->ext_jump) {                                                  /* bounced by an enemy / spring */
        if (r->ext_jump_speed > 5.0f) smb1m_spring(m, (smb1_buttons(pl) & SMB1_A) != 0);
        else smb1m_stomp(m, 0);
        r->ext_jump = 0;
    }
    int st0 = *S1(r, "Player_State");
    smb1_motion mo;
    smb1m_frame(m, smb1_buttons(pl), swim, water_top, &mo);
    smb1_sounds(r);
    /* SMB1 moves in whole pixels (1, 2, 1, 2... at 1.5 px a frame), which judders against NSMBW's
       smooth camera: the player moves by the speed instead - the same distance on average;
       up and down it moves exactly as SMB1's position did (with its fraction) */
    float vx = mo.vx;
    r->move_x0 = RF(pl + PL_POS); r->move_dx = vx;
    if (*S1(r, "Player_State") == SMB1_ON_GROUND && st0 == SMB1_ON_GROUND && !mo.jumped && !swim) {
        /* on the ground NSMBW's own step moves the player at the SMB1 speed: it follows slopes
           and moving or tilting floors the way the other characters do */
        WF(pl + PL_SPEED_F, vx); WF(pl + PL_MAX_SPEED_F, vx); WF(pl + PL_ACCEL_F, 1000.0f);
        orig_fn_80056E40(ctx, base);
        r->ground_step = 1;
    } else {
        float dy = -mo.dy;                                              /* (SMB1: y down) */
        WF(RM_VEC, vx); WF(RM_VEC + 4, dy); WF(RM_VEC + 8, 0.0f);
        gcall(ctx, base, A_POS_MOVE_DELTA, 2, pl, RM_VEC);
        WF(pl + PL_SPEED, vx); WF(pl + PL_SPEED + 4, dy); WF(pl + PL_SPEED_F, vx);
        r->ground_step = 0;
    }
    W8(pl + PL_DIRECTION, *S1(r, "PlayerFacingDir") == SMB1_FACE_LEFT ? 1 : 0);
    r->controlled = 1;
}

/* ---- the goal pole, the SMB1 way (FlagpoleSlide / PlayerEndLevel) ----
 * NSMBW's own goal sequence goes on as usual (it drives the course clear); what is drawn is SMB1
 * Mario: he slides down the pole at SMB1's climbing speed (the 1/256 accumulator gets $FF a frame:
 * 1 pixel a frame), waits for the flag (SMB1's flag comes down from the top at 2 pixels a frame:
 * 61 frames), swings round to the other side of the pole (ClimbAdderLow +14, facing left), lets
 * go after ClimbSideTimer ($18 frames), and walks right with SMB1's walking (AutoControlPlayer
 * with right) until he reaches the castle, where he's gone. He is drawn over everything meanwhile
 * (over the pole, in front of the other players doing their poses). His pictures are SMB1's
 * (PlayerGfxHandler on his RAM: climbing while he slides, then walking). */
#define A_CHECK_GROUND 0x800757B0u      /* dBc_c::checkGround(const mVec3_c *, float *out, u8 layer, u8, s8) */
#define PL_LAYER       0x38F
#define PL_CASTLE_X    0x3FC             /* mWarpPos.x: the goal castle (setDemoGoal) */
enum { G_NONE, G_SLIDE, G_WAIT, G_FLIP, G_WALK, G_GONE };
static float ground_below(ppc_context *ctx, uint8_t *base, uint32_t pl, float x, float y) {
    WF(RM_VEC, x); WF(RM_VEC + 4, y); WF(RM_VEC + 8, RF(pl + PL_POS + 8)); WF(RM_VEC + 12, y - 1000.0f);
    if (!gcall(ctx, base, A_CHECK_GROUND, 5, RM_VEC, RM_VEC + 12, R8(pl + PL_LAYER), 1, (uint32_t)-1)) return y - 1000.0f;
    return RF(RM_VEC + 12);
}
/* dAcPy_c::setDemoGoal(landPos, castleX, type): the player reached the goal pole */
void hle_fn_8013FCE0(ppc_context *ctx, uint8_t *base) {
    uint32_t pl = ctx->r[3]; retro_t *r = retro_of(pl);
    float y0 = r ? RF(pl + PL_POS + 4) : 0, castle = (float)ctx->f[1].d;
    if (getenv("RT_TEST_POS")) rt_log("test", "setDemoGoal: player %.1f, %.1f, castle %.1f at frame %llu",
                                      RF(pl + PL_POS), RF(pl + PL_POS + 4), castle, (unsigned long long)g_frames_presented);
    orig_fn_8013FCE0(ctx, base);
    if (!r || !R8(pl + PL_IS_DEMO) || r->style != STYLE_SMB1) return;   /* (SMB1's pole; SMB3 Mario follows NSMBW's goal) */
    memset(&r->goal, 0, sizeof r->goal);
    r->goal.phase = G_SLIDE;
    r->goal.m = r->m1;                                                  /* (his RAM as it is: size, animation) */
    rsfx(r, "flagpole");
    r->goal.pole_x = RF(pl + PL_POS);                                   /* (NSMBW's player is put on the pole's middle) */
    r->goal.x = r->goal.pole_x - 7.0f;                                  /* SMB1: left of the pole, facing it */
    r->goal.y = y0;
    r->goal.castle_x = castle;
    r->goal.end_y = ground_below(ctx, base, pl, r->goal.pole_x, y0) + 2.0f;
    if (r->goal.end_y > y0) r->goal.end_y = y0;
    rt_log("retro", "goal: pole %.1f, grabbed at %.1f, slides to %.1f, castle %.1f (frame %llu)", r->goal.pole_x, y0, r->goal.end_y, castle, (unsigned long long)g_frames_presented);
}
static void goal_step(ppc_context *ctx, uint8_t *base, retro_t *r, uint32_t pl) {
    typeof(r->goal) *g = &r->goal;
    smb1_pose po = {0};
    g->t++;
    switch (g->phase) {
    case G_SLIDE: {                                                     /* ClimbingSub, down held */
        int carry = g->dummy + 0xFF > 0xFF; g->dummy = (uint8_t)(g->dummy + 0xFF);
        if (carry) g->y -= 1.0f;
        g->slide_frames++;
        if (g->y <= g->end_y) { g->y = g->end_y; g->phase = G_WAIT; g->t = 0; }
        po.climbing = 1; po.climb_dir = 1;                              /* (left of the pole, facing it) */
        break;
    }
    case G_WAIT:                                                        /* the flag isn't down yet */
        po.climbing = 1;
        if (g->t >= 61 - g->slide_frames) { g->phase = G_FLIP; g->t = 0; g->x += 14.0f; }
        break;
    case G_FLIP:                                                        /* the other side, facing left */
        po.climbing = 1; po.face_left = 1;
        if (g->t >= 0x18) {
            g->phase = G_WALK; g->t = 0; g->x += 4.0f;                  /* lets go */
            *smb1m_ram(&g->m, "Player_State") = SMB1_FALLING;
            *smb1m_ram(&g->m, "Player_Y_Speed") = 0;
            *smb1m_ram(&g->m, "PlayerFacingDir") = SMB1_FACE_RIGHT;
        }
        break;
    case G_WALK: {                                                      /* AutoControlPlayer: right */
        smb1_motion mo; smb1m_frame(&g->m, SMB1_RIGHT, 0, 0, &mo);
        g->x += mo.vx; g->y -= mo.dy;
        float gy = ground_below(ctx, base, pl, g->x, g->y + 8.0f);
        int on = *smb1m_ram(&g->m, "Player_State") == SMB1_ON_GROUND, foot = 0;
        if (!on && g->y <= gy) { g->y = gy; foot = 1; }
        else if (on && gy >= g->y - 1.0f) { g->y = gy; foot = 1; }
        smb1m_collide(&g->m, foot, 0, 0, 0);
        if (g->x >= g->castle_x) { g->phase = G_GONE; rt_log("retro", "goal: into the castle"); }
        break;
    }
    case G_GONE: break;
    }
    if (g->phase != G_WALK && g->phase != G_GONE) { smb1m_pose(&g->m, &po); smb1m_timers(&g->m); }
    {   int mode = (int)R32(pl + PL_MODE);
        smb1m_graphics(&g->m, mode == MODE_FIRE ? SMB1_PAL_FIERY : mode == MODE_ICE ? SMB1_PAL_ICE : SMB1_PAL_MARIO, 0, &r->pic);
        char nm[4][24]; smb1m_take_sounds(&g->m, nm, 4); }                /* (none: no skidding to the castle) */
    g->hidden = g->phase == G_GONE;
    r->draw_on_top = 1;
}

/* ---- vines: SMB1 holds a vine on its left or its right side, nothing in between ----
 * Left/right don't move NSMBW's player on a vine; they swing him round to that side (ClimbingSub:
 * once per $18 frames). He is held 7 units left or right of the vine's middle (the middle of the
 * tile he caught it in), facing it. Climbing nets and rock walls stay NSMBW's. */
#define VINE_HOLD 7.0f
#define PL_FENCE_TYPE 0x2B8         /* mBc.mFenceType: 0 ivy (vines, beanstalks), 1 net, 2 rock wall */
static void vine_before(retro_t *r, uint32_t pl, const char *st) {
    int on = !strcmp(st, "Vine") && R32(pl + PL_FENCE_TYPE) == 0;   /* (only vines: nets and walls as NSMBW's) */
    if (!on) { r->vine.on = 0; return; }
    uint16_t k = R16(pl + PL_KEY + 4), kt = R16(pl + PL_KEY + 6);
    if (!r->vine.on) {
        r->vine.on = 1; r->vine.timer = 0;
        float x = RF(pl + PL_POS);
        r->vine.cx = floorf(x / 16.0f) * 16.0f + 8.0f;
        r->vine.side = x >= r->vine.cx;
    }
    if (r->vine.timer) r->vine.timer--;
    int want = (k & KEY_LEFT) && !(k & KEY_RIGHT) ? 0 : (k & KEY_RIGHT) && !(k & KEY_LEFT) ? 1 : -1;
    if (want >= 0 && want != r->vine.side && !r->vine.timer) { r->vine.side = want; r->vine.timer = 0x18; }
    if (!(k & (KEY_LEFT | KEY_RIGHT))) r->vine.timer = 0;            /* (InitCSTimer) */
    W16(pl + PL_KEY + 4, k & ~(KEY_LEFT | KEY_RIGHT));                  /* NSMBW doesn't move him sideways */
    W16(pl + PL_KEY + 6, kt & ~(KEY_LEFT | KEY_RIGHT));
}
static void vine_after(ppc_context *ctx, uint8_t *base, retro_t *r, uint32_t pl) {
    if (!r->vine.on || strcmp(state_name(ctx, base, pl + PL_STATE_MGR), "Vine")) { r->vine.on = 0; return; }
    WF(pl + PL_POS, r->vine.cx + (r->vine.side ? VINE_HOLD : -VINE_HOLD));
    W8(pl + PL_DIRECTION, r->vine.side ? 1 : 0);                      /* (facing the vine) */
}

/* ---- SMB1 Mario's picture this frame: PlayerGfxHandler on his RAM. In the states NSMBW moves
   him in, his RAM is first set as SMB1's would be for what he is doing (smb1m_pose: dead, on a
   vine or a net, in the air, walking at his speed) and its timers run; his size follows NSMBW's
   (growing / shrinking as SMB1 shows it when it changes in play), Fire Mario's palette flashes
   when he gets one, the star's cycles. ---- */
static void smb1_picture_step(ppc_context *ctx, uint8_t *base, retro_t *r, uint32_t pl, int dead, int prev_mode) {
    smb1_mario *m = &r->m1;
    int mode = (int)R32(pl + PL_MODE), small = mode == MODE_SMALL || mode == MODE_MINI;
    int was_small = prev_mode == MODE_SMALL || prev_mode == MODE_MINI;
    if (mode != prev_mode && !dead && r->age > 1) {
        smb1m_set_size(m, small, small != was_small);
        if (small == was_small && (mode == MODE_FIRE || mode == MODE_ICE)) smb1m_fire_flash(m);
    } else smb1m_set_size(m, small, 0);
    if (!r->controlled) {
        smb1_pose po = {0};
        const char *st = R8(pl + PL_IS_DEMO) ? state_name(ctx, base, pl + PL_DEMO_MGR) : state_name(ctx, base, pl + PL_STATE_MGR);
        uint32_t bg = R32(pl + PL_BG_CROSS1);
        float vx = RF(pl + PL_SPEED), vy = RF(pl + PL_SPEED + 4);
        po.face_left = R8(pl + PL_DIRECTION) != 0;
        if (dead || strstr(st, "Down") || strstr(st, "Dead")) po.dead = 1;
        else if (r->vine.on) { po.climbing = 1; po.climb_dir = vy > 0.01f ? -1 : vy < -0.01f ? 1 : 0; po.face_left = r->vine.side; }
        else if (strstr(st, "Vine") || strstr(st, "Pole") || strstr(st, "Ivy") || strstr(st, "Hang")) {
            po.climbing = 1; po.climb_dir = vy > 0.01f ? -1 : vy < -0.01f ? 1 : fabsf(vx) > 0.01f ? -1 : 0;
        } else if (!(bg & BGC_FOOT) && fabsf(vy) > 0.01f) { po.in_air = 1; po.swimming = strstr(st, "Swim") != NULL; }
        else {
            int sp = (int)lrintf(vx * 16.0f); po.speed = sp > 0x28 ? 0x28 : sp < -0x28 ? -0x28 : sp;
            po.crouching = strstr(st, "Crouch") != NULL;
        }
        smb1m_pose(m, &po);
        smb1m_timers(m);
    }
    int star = (int)R32(pl + PL_STAR_TIMER);
    smb1m_graphics(m, mode == MODE_FIRE ? SMB1_PAL_FIERY : mode == MODE_ICE ? SMB1_PAL_ICE : SMB1_PAL_MARIO, star > 0 ? star : 0, &r->pic);
    if (r->controlled) smb1_sounds(r); else { char nm[4][24]; smb1m_take_sounds(m, nm, 4); }   /* (the skid: only his own) */
}

/* SMB1 Mario on a world map (issue #30): small SMB1 Mario walking without a stop, whatever his
   power-up - as SMB3's own map marker always animates. (SMB3's map: its players don't run their
   own update there, so nothing else makes his picture) */
static void smb1_map_walk(smb1_mario *m, int face_left, smb1_picture *pic) {
    smb1m_set_size(m, 1, 0);
    smb1_pose po = {0}; po.face_left = face_left; po.speed = face_left ? -0x18 : 0x18;
    smb1m_pose(m, &po); smb1m_timers(m);
    smb1m_graphics(m, SMB1_PAL_MARIO, 0, pic);
    char nm[4][24]; smb1m_take_sounds(m, nm, 4);
}

/* effects made while a retro player runs its own code are its own: none (rt: fx_block) */
static int fx_block;
static retro_t *acting;              /* the retro player whose update is running (sounds made now are its) */

/* dAcPy_c::executeMain: after it, the collision results go to the SMB1 / SMB3 code */
void hle_fn_801438A0(ppc_context *ctx, uint8_t *base) {
    uint32_t pl = ctx->r[3];
    { void smb3_stage_player_exec(uint32_t pl); smb3_stage_player_exec(pl); }   /* (the SMB3 stage: the game ran this frame - not paused, not stopped) */
    retro_t *r = retro_of(pl);
    { int smb3_map_player_exec(ppc_context *ctx, uint8_t *base, uint32_t pl); if (smb3_map_player_exec(ctx, base, pl)) {
        if (r && r->style == STYLE_SMB1) smb1_map_walk(&r->m1, R8(pl + PL_DIRECTION) != 0, &r->pic);   /* (his picture there: issue #30) */
        return; } }   /* (the SMB3 map: its players - an NES character too - walk the map, not NSMBW's course: no physics of their own there, or they fall out of it) */
    { void dummies_player_exec(ppc_context *ctx, uint8_t *base, uint32_t pl); dummies_player_exec(ctx, base, pl); }   /* (artificial players: what they press next - rt_dummies.c) */
    if (!r) { orig_fn_801438A0(ctx, base); return; }
    r->controlled = 0;                                                  /* (set by the move step, if it runs) */
    r->in_execute = 1;
    vine_before(r, pl, state_name(ctx, base, pl + PL_STATE_MGR));
    fx_block++; retro_t *was_acting = acting; acting = r;
    orig_fn_801438A0(ctx, base);
    fx_block--; acting = was_acting;
    r->in_execute = 0;
    vine_after(ctx, base, r, pl);
    r->age++;
    uint32_t bg = R32(pl + PL_BG_CROSS1);
    if (r->controlled && r->style == STYLE_SMB3) {
        smb3_player *p = &r->s3;                                         /* (Player_DetectSolids, from NSMBW's collision) */
        if (bg & BGC_FOOT) smb3p_land(p); else if (!p->Player_InAir && !p->Player_InWater) smb3p_leave_ground(p);
        if ((bg & BGC_HEAD) && (p->Player_YVel & 0x80) && p->Player_InAir) {
            if (!r->bump_t) { r->bump_t = 6; r->bump_sound = r->obj_sound_frame == g_frames_presented; }
            smb3p_ceiling(p);
        }
        float moved = RF(pl + PL_POS) - r->move_x0, need = r->ground_step ? 0.5f : 1.0f;
        if (r->move_dx > 0 && moved < r->move_dx * need - 0.01f) smb3p_wall(p, 1);
        if (r->move_dx < 0 && moved > r->move_dx * need + 0.01f) smb3p_wall(p, 2);
        smb3p_special_frames(p);
    } else if (r->controlled) {
        if ((bg & BGC_HEAD) && !r->bump_t && (int8_t)*S1(r, "Player_Y_Speed") <= 0) {   /* (what it hit: retro_sound) */
            r->bump_t = 6; r->bump_sound = r->obj_sound_frame == g_frames_presented;   /* (already heard: a coin from the block) */
        }
        /* a wall: the collision moved the player back from where SMB1 sent it (the BgCross wall
           bits don't say which side reliably) */
        float moved = RF(pl + PL_POS) - r->move_x0, need = r->ground_step ? 0.5f : 1.0f;   /* (slopes: cos) */
        smb1m_collide(&r->m1, (bg & BGC_FOOT) != 0, (bg & BGC_HEAD) != 0,
                      r->move_dx > 0 && moved < r->move_dx * need - 0.01f, r->move_dx < 0 && moved > r->move_dx * need + 0.01f);
    }
    if (r->bump_t && !--r->bump_t && !r->bump_sound) rsfx(r, "bump");   /* (nothing came of it: a bump) */
    /* the goal pole */
    if (r->goal.phase && !(R8(pl + PL_IS_DEMO) && !strcmp(state_name(ctx, base, pl + PL_DEMO_MGR), "DemoGoal"))) { r->goal.phase = G_NONE; r->draw_on_top = 0; }
    if (r->goal.phase) goal_step(ctx, base, r, pl);
    /* death, power-ups and power-downs */
    const char *dst = R8(pl + PL_IS_DEMO) ? state_name(ctx, base, pl + PL_DEMO_MGR) : "";
    {   static char last_demo[8][32]; int n = (int)(r - R);             /* into a pipe */
        if (!strncmp(dst, "DemoInDokan", 11) && strncmp(last_demo[n], "DemoInDokan", 11) && r->age > 1) rsfx(r, "pipepowerdown");
        snprintf(last_demo[n], sizeof last_demo[n], "%s", dst); }
    int dead = strstr(dst, "Down") || strstr(dst, "Dead") || strstr(dst, "EatDie") || strstr(dst, "FallDown") || strstr(dst, "FireDown");
    if (dead && !r->was_dead) { sfx_stop_all(); if (r->style != STYLE_SMB3) rsfx(r, "death"); }   /* (SMB3's death is a song: NSMBW's miss music for now) */
    r->was_dead = dead;
    int mode = (int)R32(pl + PL_MODE), prev_mode = r->last_mode;
    if (mode != r->last_mode && !dead && !R8(pl + PL_IS_DEMO) && r->was_controlled) {
        if (mode == MODE_SMALL || (mode == MODE_MUSHROOM && r->last_mode != MODE_SMALL && r->last_mode != MODE_MINI)) rsfx(r, "pipepowerdown");
        else rsfx(r, "powerup");
    }
    r->last_mode = mode;
    if (r->style == STYLE_SMB1 && !r->goal.phase) smb1_picture_step(ctx, base, r, pl, dead, prev_mode);
    r->was_controlled = r->controlled;
    {   static int started; if (r->controlled) started = 1; if (started) test_script_step(); }
    {   const char *e = getenv("RT_RETRO_MODE");                    /* testing: RT_RETRO_MODE=n - that power-up (rt_powerup.h), once the player moves */
        static uint32_t given; if (e && r->controlled && given != r->uid) { given = r->uid; uint32_t v = (uint32_t)atoi(e);
            W32(pl + 5344, v); gcall(ctx, base, R32(R32(pl + 96) + 228), 3, pl, v, 0);   /* (mNextMode; setPowerup(v, no demo): smb3_stage.c set_powerup_now) */
            rt_log("retro", "test: power-up %u", v); } }
    {   static int star = -1; if (star < 0) star = getenv("RT_RETRO_STAR") != NULL;      /* testing: invincible */
        if (star) W32(pl + 0x1070, 600); }
    {   static int lg = -1; if (lg < 0) lg = getenv("RT_RETROLOG") != NULL;     /* testing: a line per frame */
        if (lg && r->style == STYLE_SMB3) rt_log("retro", "%s %s%s%s pos %.1f,%.1f bg %08X smb3 air %d xv %02X yv %02X power %02X fly %02X wag %02X tail %02X duck %d frame %02X flip %02X keys %04X slope %d slide %02X angle %d",
                       r->controlled ? "smb3" : "nsmbw", state_name(ctx, base, pl + PL_STATE_MGR), R8(pl + PL_IS_DEMO) ? "/" : "", dst, RF(pl + PL_POS), RF(pl + PL_POS + 4),
                       R32(pl + PL_BG_CROSS1), r->s3.Player_InAir, r->s3.Player_XVel, r->s3.Player_YVel, r->s3.Player_Power, r->s3.Player_FlyTime, r->s3.Player_WagCount,
                       r->s3.Player_TailAttack, r->s3.Player_IsDucking, r->s3.Player_Frame, r->s3.Player_FlipBits, R16(pl + PL_KEY + 4),
                       r->s3.slope_eff, r->s3.Player_Slide, (int)(int16_t)gcall(ctx, base, 0x800708C0u, 2, pl + 492, 0));
        else if (lg) rt_log("retro", "%s %s%s%s pos %.1f,%.1f bg %08X smb1 st %d xs %02X ys %02X face %d keys %04X goal %d %.1f,%.1f",
                       r->controlled ? "smb1" : "nsmbw", state_name(ctx, base, pl + PL_STATE_MGR), R8(pl + PL_IS_DEMO) ? "/" : "", dst, RF(pl + PL_POS), RF(pl + PL_POS + 4),
                       R32(pl + PL_BG_CROSS1), *S1(r, "Player_State"), *S1(r, "Player_X_Speed"), *S1(r, "Player_Y_Speed"), *S1(r, "PlayerFacingDir"), R16(pl + PL_KEY + 4),
                       r->goal.phase, r->goal.x, r->goal.y); }
}

/* dAcPy_c::setJump(speedY f1, speedF f2, allowSteer, keyMode, jumpMode): from outside the player's
   own update it is a bounce (stomping an enemy, a spring, another player's head) */
void hle_dAcPy_vf3FC(ppc_context *ctx, uint8_t *base) {
    retro_t *r = retro_of(ctx->r[3]);
    if (r && !r->in_execute) { r->ext_jump = 1; r->ext_jump_speed = (float)ctx->f[1].d; }
    orig_dAcPy_vf3FC(ctx, base);
}
/* moves SMB1 doesn't have */
void hle_fn_801285D0(ppc_context *ctx, uint8_t *base) {        /* dAcPy_c: start a wall slide? (1 = did) */
    if (retro_of(ctx->r[3])) { ctx->r[3] = 0; return; }
    orig_fn_801285D0(ctx, base);
}
void hle_fn_801266B0(ppc_context *ctx, uint8_t *base) {        /* dAcPy_c::setHipAttackAction */
    if (retro_of(ctx->r[3])) { ctx->r[3] = 0; return; }
    orig_fn_801266B0(ctx, base);
}
void hle_fn_8005E780(ppc_context *ctx, uint8_t *base) {        /* dAcPyKey_c::triggerShakeJump */
    uint32_t pl = ctx->r[3] - PL_KEY;
    if (pl >= 0x80000000u && R32(pl) && retro_of(pl) && R32(pl + PL_MODE) != MODE_PROPELLER) { ctx->r[3] = 0; return; }
    orig_fn_8005E780(ctx, base);
}

/* no particles: the dEf::createPlayerEffect family (first argument: the player number) */
static int retro_player_no(int n) {
    if (n < 0 || n >= 8) return 0;
    for (int i = 0; i < 8; i++) if (R[i].actor && (int8_t)R8(R[i].actor + PL_PLR_NO) == n && retro_of(R[i].actor)) return 1;
    return 0;
}
static void pe_log(ppc_context *ctx, int name_reg, int dropped) {
    static int lg = -1; if (lg < 0) lg = getenv("RT_EFFECT_LOG") != NULL;
    if (!lg) return;
    uint32_t np = ctx->r[name_reg]; char nm[48] = "?"; int i;
    if (np >= 0x80000000u && np < 0x81800000u) { for (i = 0; i < 47 && R8(np + i); i++) nm[i] = (char)R8(np + i); nm[i] = 0; }
    rt_log("effect", "player %d: %s%s (lr %08X)", (int)ctx->r[3], nm, dropped ? " - dropped (retro)" : "", ctx->lr);
}
#define NO_EFFECT(fn, name_reg) void hle_##fn(ppc_context *ctx, uint8_t *base) { \
    int drop = retro_player_no((int)ctx->r[3]); pe_log(ctx, name_reg, drop); \
    if (drop) { ctx->r[3] = 0; return; } orig_##fn(ctx, base); }
NO_EFFECT(createPlayerEffect__3dEfFiPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 4)
NO_EFFECT(createPlayerEffect__3dEfFiPQ23mEf13levelEffect_cPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 5)
NO_EFFECT(createPlayerEffect__3dEfFiPQ23dEf14followEffect_cPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 5)
NO_EFFECT(createPlayerEffect_change__3dEfFiPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 4)
NO_EFFECT(createPlayerEffect_change__3dEfFiPQ23mEf13levelEffect_cPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 5)
NO_EFFECT(createPlayerEffect_change__3dEfFiPQ23dEf14followEffect_cPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 5)

/* ---- what SMB1 Mario can't do ----
 * State changes go through the state manager's changeState (fn_80047430, r3 = the manager, r4 =
 * the new state's sStateID): for a retro player these don't happen - sliding down slopes (Slip),
 * crouching while small (Crouch, SitJump: only the big SMB1 Mario ducks), lifting up another
 * player (LiftUp), riding Yoshi (RideYoshi). */
void hle_fn_80047430(ppc_context *ctx, uint8_t *base) {
    uint32_t mgr = ctx->r[3], id = ctx->r[4];
    if (mgr > 0x80000000u + PL_STATE_MGR && id >= 0x80000000u) {
        uint32_t pl = mgr - PL_STATE_MGR;
        if (R32(pl + 0x60) == VT_DACPY && retro_of(pl)) {
            uint32_t np = R32(id + 4); char nm[48] = ""; int i;
            if (np >= 0x80000000u && np < 0x81800000u) { for (i = 0; i < 47 && R8(np + i); i++) nm[i] = (char)R8(np + i); nm[i] = 0; }
            const char *st = strstr(nm, "StateID_"); st = st ? st + 8 : nm;
            int mode = (int)R32(pl + PL_MODE), small = mode == MODE_SMALL || mode == MODE_MINI;
            if (!strcmp(st, "Slip") || !strcmp(st, "LiftUp") || !strcmp(st, "RideYoshi") ||
                (small && (!strcmp(st, "Crouch") || !strcmp(st, "SitJump")))) {
                static int lg = -1; if (lg < 0) lg = getenv("RT_RETROLOG") != NULL;
                if (lg) rt_log("retro", "no %s for retro Mario", st);
                return;
            }
        }
    }
    orig_fn_80047430(ctx, base);
}
/* daYoshi_c: let a player get on (r4 = the player; 1 = got on) */
void hle_fn_8014eb70__9daYoshi_cFP7dAcPy_ci(ppc_context *ctx, uint8_t *base) {
    if (retro_of(ctx->r[4])) { ctx->r[3] = 0; return; }
    orig_fn_8014eb70__9daYoshi_cFP7dAcPy_ci(ctx, base);
}
/* dAcPy_c::spinLiftUp(actor, really): pick up / carry something (shells, blocks, players) */
void hle_fn_8012E400(ppc_context *ctx, uint8_t *base) {
    retro_t *r = retro_of(ctx->r[3]);
    if (r && r->style != STYLE_SMB3) { ctx->r[3] = 0; return; }        /* (SMB3 Mario holds shells with B: NSMBW's carry) */
    orig_fn_8012E400(ctx, base);
}

/* ---- no particles ----
 * Every effect made while a retro player runs (its executeMain, its draw) is dropped at the
 * effect library (mEf::createEffect and the effect_c / levelEffect_c ones), not only the
 * player's own dEf::createPlayerEffect calls (those are above). RT_EFFECT_LOG=1 logs the
 * effects made (name, who). */
static int map_effect_is_retro(ppc_context *ctx, int name_reg, int pos_reg);
static int effect_name_arg(int which) { return which == 0 ? 3 : 4; }
static int fx_drop(ppc_context *ctx, int which) {
    static int none = -1; if (none < 0) none = getenv("RT_NO_EFFECTS") != NULL;   /* testing: no effects at all */
    int drop = fx_block > 0 || none ? 1
             : which == 0 && ctx->lr == 0x801033ECu ? map_effect_is_retro(ctx, 3, 5)   /* (dWmEffectManager_c::playEffect: the world map) */
             : which == 1 ? map_effect_is_retro(ctx, 4, 0) : 0;                     /* (the map also makes some straight through effect_c) */
    static int lg = -1; if (lg < 0) lg = getenv("RT_EFFECT_LOG") != NULL;
    if (lg) {
        uint32_t np = ctx->r[effect_name_arg(which)]; char nm[48] = "?"; int i;
        if (np >= 0x80000000u && np < 0x81800000u) { for (i = 0; i < 47 && R8(np + i); i++) nm[i] = (char)R8(np + i); nm[i] = 0; }
        rt_log("effect", "%s%s (lr %08X, frame %llu)", nm, drop ? " - dropped (retro)" : "", ctx->lr, (unsigned long long)g_frames_presented);
    }
    return drop;
}
#define FX_HOOK(fn, which) void hle_##fn(ppc_context *ctx, uint8_t *base) { \
    if (fx_drop(ctx, which)) { ctx->r[3] = 0; return; } orig_##fn(ctx, base); }
FX_HOOK(createEffect__3mEfFPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 0)
FX_HOOK(createEffect__Q23mEf8effect_cFPCci, 1)
FX_HOOK(createEffect__Q23mEf8effect_cFPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 1)
FX_HOOK(createEffect__Q23mEf8effect_cFPCcUlPC6mMtx_c, 1)
FX_HOOK(createEffect__Q23mEf13levelEffect_cFPCci, 1)
FX_HOOK(createEffect__Q23mEf13levelEffect_cFPCcUlPC7mVec3_cPC7mAng3_cPC7mVec3_c, 1)
FX_HOOK(createEffect__Q23mEf13levelEffect_cFPCcUlPC6mMtx_c, 1)
/* EGG::Effect::create (all of the above end here; some code calls it straight) */
void hle_create__Q23EGG6EffectFv(ppc_context *ctx, uint8_t *base) {
    static int lg = -1; if (lg < 0) lg = getenv("RT_EFFECT_LOG") != NULL;
    if (lg) { uint32_t e = ctx->r[3]; char nm[33] = ""; int i;
        for (i = 0; i < 32 && R8(e + 4 + i) >= 0x20 && R8(e + 4 + i) < 0x7F; i++) nm[i] = (char)R8(e + 4 + i); nm[i] = 0;
        rt_log("effect", "EGG create %s%s (lr %08X)", nm, fx_block ? " - dropped (retro)" : "", ctx->lr); }
    if (fx_block > 0 || getenv("RT_NO_EFFECTS")) { ctx->r[3] = 0; return; }
    orig_create__Q23EGG6EffectFv(ctx, base);
}

/* ---- sounds ----
 * A retro player makes SMB1's sounds (rt_sfx.c, ui/retro/mario/sfx), and only for what it does:
 *   jump / jumpsmall, stompswim (a swim stroke, a stomp) - from the SMB1 physics (above);
 *   bump, brick, item, coin - a block hit with its head: NSMBW's sound for what the block did
 *     (break, an item, a coin) within a few frames says which, else a bump;
 *   coin - a coin it touched (NSMBW's coin sound from the player's own update);
 *   powerup, pipepowerdown (also entering a pipe), death - from its form and state (above);
 *   fireball, 1up - NSMBW's throw-fire / 1-up sounds while it is the one acting.
 * NSMBW's own sound for those (and all of the retro player's own player sounds and voice) is not
 * played. Sound IDs (sound_list.h of the NSMBW decomp): */
enum { SE_SYS_ONE_UP = 177, SE_SYS_ONE_UP_RC = 178, SE_SYS_100COIN_ONE_UP = 179, SE_PLY_THROW_FIRE = 279,
       SE_OBJ_GET_COIN = 567, SE_OBJ_GET_COIN_SHOWER = 568, SE_OBJ_ITEM_APPEAR = 599, SE_PLY_HIT_BLOCK = 626,
       SE_PLY_HIT_BLOCK_BOUND = 627, SE_OBJ_BLOCK_BREAK = 628 };
static int retro_sound(uint32_t id, uint32_t obj) {
    /* 1 = NSMBW's sound is replaced (not played) */
    for (int i = 0; i < 8; i++) {
        retro_t *r = &R[i];
        if (!r->actor || retro_of(r->actor) != r) continue;
        int own = obj >= r->actor && obj < r->actor + 0x2A80;              /* the player's own sound object */
        if (r->bump_t && (id == SE_OBJ_BLOCK_BREAK || id == SE_OBJ_ITEM_APPEAR || id == SE_OBJ_GET_COIN)) {
            if (!r->bump_sound) { r->bump_sound = (int)id; rsfx(r, id == SE_OBJ_BLOCK_BREAK ? "brick" : id == SE_OBJ_ITEM_APPEAR ? "item" : "coin"); }
            return 1;
        }
        if (r->bump_t && (id == SE_PLY_HIT_BLOCK || id == SE_PLY_HIT_BLOCK_BOUND)) return 1;
        if (acting == r || own) {
            if (id == SE_OBJ_GET_COIN || id == SE_OBJ_GET_COIN_SHOWER) { rsfx(r, "coin"); r->obj_sound_frame = g_frames_presented; return 1; }
            if (id == SE_OBJ_BLOCK_BREAK || id == SE_OBJ_ITEM_APPEAR) {
                rsfx(r, id == SE_OBJ_BLOCK_BREAK ? "brick" : "item"); r->obj_sound_frame = g_frames_presented; return 1; }
            if (id == SE_SYS_ONE_UP || id == SE_SYS_ONE_UP_RC || id == SE_SYS_100COIN_ONE_UP) { rsfx(r, "1up"); return 1; }
            if (id == SE_PLY_THROW_FIRE) {                              /* (the throwing pictures: SMB3's Player_FireCount, SMB1's FireballThrowingTimer) */
                rsfx(r, "fireball"); if (r->style == STYLE_SMB3) smb3p_fired(&r->s3); else smb1m_fire(&r->m1); return 1; }
            if (own) return 1;                                          /* (NSMBW's player sounds and voice) */
        }
    }
    return 0;
}
static int se_log(ppc_context *ctx, const char *what, uint32_t id) {
    static int lg = -1; if (lg < 0) lg = getenv("RT_SE_LOG") != NULL;
    if (lg) rt_log("se", "%s %u obj %08X lr %08X acting %d frame %llu", what, id, ctx->r[3], ctx->lr, acting ? (int)(acting - R) : -1, (unsigned long long)g_frames_presented);
    return lg;
}
int smb3_music_sound(uint32_t id);   /* (SMB3Disassembly/port/smb3_stage_music.inc: 1 = NSMBW's music, not played in the SMB3 stage) */
int smb3_music_leave(ppc_context *ctx, uint8_t *base);   /* (smb3_stage_music.inc: SMB3 left - its music stopped, once; 1 = it did something) */
static void smb3_left(ppc_context *ctx, uint8_t *base) {               /* (the first NSMBW sound after SMB3 was left - the title's music: SMB3's stopped first, issue #39) */
    uint32_t keep[32]; memcpy(keep, ctx->r, sizeof keep); uint32_t lr = ctx->lr;
    if (smb3_music_leave(ctx, base)) { memcpy(ctx->r, keep, sizeof keep); ctx->lr = lr; }
}
/* nw4r::snd::SoundStartable::detail_StartSound / detail_HoldSound(handle r4, id r5, info r6) */
void hle_detail_StartSound__Q34nw4r3snd14SoundStartableFPQ34nw4r3snd11SoundHandleUlPCQ44nw4r3snd14SoundStartable9StartInfo(ppc_context *ctx, uint8_t *base) {
    se_log(ctx, "start", ctx->r[5]);
    smb3_left(ctx, base);
    if (smb3_music_sound(ctx->r[5])) { ctx->r[3] = 1; return; }         /* (NSMBW's music in the SMB3 stage: SMB3's instead) */
    if (retro_sound(ctx->r[5], ctx->r[3])) { ctx->r[3] = 1; return; }    /* (START_ERR_LOW_PRIORITY: not played) */
    orig_detail_StartSound__Q34nw4r3snd14SoundStartableFPQ34nw4r3snd11SoundHandleUlPCQ44nw4r3snd14SoundStartable9StartInfo(ctx, base);
}
void hle_detail_HoldSound__Q34nw4r3snd14SoundStartableFPQ34nw4r3snd11SoundHandleUlPCQ44nw4r3snd14SoundStartable9StartInfo(ppc_context *ctx, uint8_t *base) {
    smb3_left(ctx, base);
    uint32_t obj = ctx->r[3];
    if (smb3_music_sound(ctx->r[5])) { ctx->r[3] = 1; return; }
    for (int i = 0; i < 8; i++) if (R[i].actor && obj >= R[i].actor && obj < R[i].actor + 0x2A80 && retro_of(R[i].actor)) { ctx->r[3] = 1; return; }   /* (the player's held sounds) */
    orig_detail_HoldSound__Q34nw4r3snd14SoundStartableFPQ34nw4r3snd11SoundHandleUlPCQ44nw4r3snd14SoundStartable9StartInfo(ctx, base);
}
/* daPyMng_c::startMissBGM(player): the SMB1 death sound instead */
void hle_startMissBGM__9daPyMng_cFi(ppc_context *ctx, uint8_t *base) {
    int n = (int)ctx->r[3];
    if (n >= 0 && n < 8 && R[n].actor && retro_of(R[n].actor)) return;
    orig_startMissBGM__9daPyMng_cFi(ctx, base);
}

/* ================================================================== drawing */
/* SMB3 Mario's picture: SMB3's own Player_Frame while its physics moves him; in NSMBW's other
   states the SMB3 frame for it (Player_ClimbFrame, PipeMove_Frame, PF_DIE, the jump frames
   (Airship_JumpFrameByPup), the walk cycle) */
static void pick_frame3(ppc_context *ctx, uint8_t *base, retro_t *r, uint32_t pl) {
    int mode = (int)R32(pl + PL_MODE);
    r->suit3 = smb3_suit_of(mode, &r->pal3);
    if (r->controlled) { r->frame = r->s3.Player_Frame; r->flip3 = r->s3.Player_FlipBits; return; }
    static const uint8_t walk[SMB3_SUITS][4] = {{0x3E, 0x3F, 0x3E, 0x3F}, {0x0C, 0x0D, 0x0E, 0x0D}, {0x0C, 0x0D, 0x0E, 0x0D},
        {0x00, 0x01, 0x02, 0x01}, {0x00, 0x01, 0x02, 0x01}, {0x00, 0x01, 0x02, 0x01}, {0x0C, 0x0D, 0x0E, 0x0D}};   /* (Player_WalkFramesByPUp) */
    static const uint8_t climb[SMB3_SUITS] = {0x4A, 0x2C, 0x2C, 0x2C, 0x28, 0x2C, 0x2C};   /* (Player_ClimbFrame) */
    static const uint8_t jump[SMB3_SUITS] = {0x40, 0x4F, 0x4F, 0x50, 0x02, 0x50, 0x4F};    /* (Airship_JumpFrameByPup) */
    int su = r->suit3;
    r->flip3 = R8(pl + PL_DIRECTION) ? 0 : SMB3_HFLIP;
    const char *st = R8(pl + PL_IS_DEMO) ? state_name(ctx, base, pl + PL_DEMO_MGR) : state_name(ctx, base, pl + PL_STATE_MGR);
    uint32_t bg = R32(pl + PL_BG_CROSS1);
    float vx = RF(pl + PL_SPEED), vy = RF(pl + PL_SPEED + 4);
    r->anim_t++;
    if (strstr(st, "Down") || strstr(st, "Dead")) { r->suit3 = SMB3_SMALL; r->pal3 = 0; r->frame = PF3_DIE; r->flip3 = 0; return; }
    if (strstr(st, "Vine") || strstr(st, "Pole") || strstr(st, "Ivy") || strstr(st, "Hang") || (strstr(st, "Goal") && !(bg & BGC_FOOT))) {
        r->frame = climb[su];                                           /* (Player_DoClimbAnim: turned round every 8 frames as it climbs) */
        if (fabsf(vx) + fabsf(vy) > 0.01f && (r->anim_t / 8) & 1) r->flip3 ^= SMB3_HFLIP;
        return;
    }
    if (strstr(st, "Dokan") && !strstr(st, "DokanL") && !strstr(st, "DokanR")) { r->frame = su ? PF3_INPIPE_BIG : PF3_INPIPE_SMALL; return; }   /* (PipeMove_Frame: facing the screen) */
    if (!(bg & BGC_FOOT) && fabsf(vy) > 0.01f) { r->frame = jump[su]; return; }
    if (fabsf(vx) > 0.05f) { r->frame = walk[su][(r->anim_t / 5) & 3]; return; }
    r->frame = walk[su][2];
}
static void pick_frame(ppc_context *ctx, uint8_t *base, retro_t *r, uint32_t pl) {
    if (r->style == STYLE_SMB3) pick_frame3(ctx, base, r, pl);         /* (SMB1 Mario's: made with the frame, smb1_picture_step / goal_step) */
}

/* one sprite quad: q = top-left, top-right, bottom-right, bottom-left in the space of the
   position matrix at mtx (guest address) */
static void tex_quad_draw(ppc_context *ctx, uint8_t *base, uint32_t to, uint32_t tex, int tw, int th, float u0, float v0, float u1, float v1,
                          uint32_t mtx, const float q[4][3], int on_top);
/* SMB1 Mario's picture (feet at the quad's bottom edge) */
static void smb1_draw(ppc_context *ctx, uint8_t *base, const smb1_picture *p, uint32_t mtx, const float q[4][3], int on_top) {
    int k = smb1_texture(p);
    if (k < 0) return;
    tex_quad_draw(ctx, base, S1_TEXOBJ + (uint32_t)k * 0x20, S1_TEX + (uint32_t)k * 4096u, 32, 32, 0.0f, 0.0f, 1.0f, 1.0f, mtx, q, on_top);
}
/* SMB3 Mario's frame f (Player_Frame): its cell, mirrored when facing right (SMB3's frames face
   left: SPR_HFLIP turns him round), upside down with SPR_VFLIP */
static void sm3_draw(ppc_context *ctx, uint8_t *base, sm3sheet_t *sh, int f, int flipbits, uint32_t mtx, const float q[4][3], int on_top) {
    if (f < 0 || f >= SM3_FRAMES) f = 0x0E;
    float u0 = (float)((f % 16) * SM3_CELL) / SM3_TW, u1 = u0 + (float)SM3_CELL / SM3_TW;
    float v0 = (float)((f / 16) * SM3_CELL) / SM3_TH, v1 = v0 + (float)SM3_CELL / SM3_TH;
    if (flipbits & SMB3_HFLIP) { float t = u0; u0 = u1; u1 = t; }
    if (flipbits & 0x80) { float t = v0; v0 = v1; v1 = t; }
    int k = (int)(sh - &sm3_sheets[0][0]);
    tex_quad_draw(ctx, base, SM3_TEXOBJ + (uint32_t)k * 0x20, sh->tex, SM3_TW, SM3_TH, u0, v0, u1, v1, mtx, q, on_top);
}
static void tex_quad_draw(ppc_context *ctx, uint8_t *base, uint32_t to, uint32_t tex, int tw, int th, float u0, float v0, float u1, float v1,
                          uint32_t mtx, const float q[4][3], int on_top) {
    /* GX state (the scene's own state is invalidated around it) */
    gcall(ctx, base, A_G3D_INVALIDATE, 1, 0x7FF);
    gcall(ctx, base, A_DISABLE_IND_TEX, 0);
    gcall(ctx, base, A_GXClearVtxDesc, 0);
    gcall(ctx, base, A_GXSetVtxDesc, 2, 9, 1);                 /* POS direct */
    gcall(ctx, base, A_GXSetVtxDesc, 2, 13, 1);                /* TEX0 direct */
    gcall(ctx, base, A_GXSetVtxAttrFmt, 5, 0, 9, 1, 4, 0);        /* fmt 0: POS XYZ f32 */
    gcall(ctx, base, A_GXSetVtxAttrFmt, 5, 0, 13, 1, 4, 0);       /* TEX0 ST f32 */
    gcall(ctx, base, A_GXSetNumChans, 1, 0);
    gcall(ctx, base, A_GXSetNumTexGens, 1, 1);
    gcall(ctx, base, A_GXSetTexCoordGen2, 6, 0, 1, 4, 60, 0, 125);   /* TEXCOORD0 = TEX0, identity */
    gcall(ctx, base, A_GXSetNumIndStages, 1, 0);
    gcall(ctx, base, A_GXSetTevDirect, 1, 0);
    gcall(ctx, base, A_GXSetNumTevStages, 1, 1);
    gcall(ctx, base, A_GXSetTevOrder, 4, 0, 0, 0, 0xFF);      /* stage 0: texcoord 0, map 0, no color */
    gcall(ctx, base, A_GXSetTevOp, 2, 0, 3);                    /* GX_REPLACE */
    gcall(ctx, base, A_GXSetAlphaCompare, 5, 4, 0, 0, 7, 0);    /* alpha > 0 */
    gcall(ctx, base, A_GXSetBlendMode, 4, 0, 1, 0, 0);          /* no blending */
    if (on_top) gcall(ctx, base, A_GXSetZMode, 3, 0, 7, 0);       /* over everything (no depth test) */
    else gcall(ctx, base, A_GXSetZMode, 3, 1, 3, 1);            /* LEQUAL, write */
    gcall(ctx, base, A_GXSetZCompLoc, 1, 0);                    /* depth after the alpha test */
    gcall(ctx, base, A_GXSetCullMode, 1, 0);
    gcall(ctx, base, A_GXSetColorUpdate, 1, 1);
    gcall(ctx, base, A_GXInitTexObj, 8, to, tex, (uint32_t)tw, (uint32_t)th, 6, 0, 0, 0);   /* RGBA8, clamp */
    ctx->f[1].d = 0.0; ctx->f[2].d = 0.0; ctx->f[3].d = 0.0;
    gcall(ctx, base, A_GXInitTexObjLOD, 8, to, 0, 0, 0, 0, 0, 0, 0);               /* nearest */
    gcall(ctx, base, A_GXLoadTexObj, 2, to, 0);
    gcall(ctx, base, A_GXLoadPosMtxImm, 2, mtx, 0);
    gcall(ctx, base, A_GXSetCurrentMtx, 1, 0);
    const float uv[4][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    gcall(ctx, base, A_GXBegin, 3, 0x80, 0, 4);                 /* GX_QUADS, fmt 0, 4 vertices */
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 3; j++) gx_fifo_write(fbits(q[i][j]), 4);
        for (int j = 0; j < 2; j++) gx_fifo_write(fbits(uv[i][j]), 4);
    }
    gcall(ctx, base, A_G3D_INVALIDATE, 1, 0x7FF);
}
/* the current camera's view matrix into RM_MTX (0: no camera) */
static int camera_mtx(ppc_context *ctx, uint8_t *base) {
    uint32_t cam = gcall(ctx, base, A_GET_CAMERA_BY_ID, 1, gcall(ctx, base, A_GET_CUR_CAMERA, 0));
    if (!cam) return 0;
    W32(RM_CAMERA, cam);
    gcall(ctx, base, A_GET_CAMERA_MTX, 2, RM_CAMERA, RM_MTX);
    return 1;
}

static void proc_draw(ppc_context *ctx, uint8_t *base, uint32_t proc, int draw_xlu) {
    retro_t *r = NULL;
    for (int i = 0; i < 8; i++) if (R[i].proc == proc) r = &R[i];
    if (!r || !r->draw_pending || !r->actor || r->draw_on_top != draw_xlu) return;
    r->draw_pending = 0;
    uint32_t pl = r->actor;
    if (r->goal.phase && r->goal.hidden) return;
    if (r->style == STYLE_SMB3) {                                       /* (SMB3 Mario: a 32 x 32 cell, his body in its middle, feet at the bottom) */
        sm3sheet_t *s3 = sm3_sheet(r->suit3, r->pal3);
        if (!s3 || !camera_mtx(ctx, base)) return;
        float k = R32(pl + PL_MODE) == PU_MINI ? 0.5f : 1.0f;           /* (Mini: small Mario at half size) */
        float px = RF(pl + PL_POS), py = RF(pl + PL_POS + 4), pz = RF(pl + PL_POS + 8), h = SM3_CELL * k;
        const float q[4][3] = {{px - h / 2, py + h, pz}, {px + h / 2, py + h, pz}, {px + h / 2, py, pz}, {px - h / 2, py, pz}};
        sm3_draw(ctx, base, s3, r->frame, r->flip3, RM_MTX, q, draw_xlu);
        return;
    }
    if (!camera_mtx(ctx, base)) return;
    /* SMB1 Mario: a 32 x 32 picture, his 16-wide body in its middle, feet at its bottom */
    float k = R32(pl + PL_MODE) == MODE_MINI ? 0.5f : 1.0f;             /* (Mini: small Mario at half size) */
    float px = RF(pl + PL_POS), py = RF(pl + PL_POS + 4), pz = RF(pl + PL_POS + 8), h = 32.0f * k;
    if (r->goal.phase) { px = r->goal.x; py = r->goal.y; }
    const float q[4][3] = {{px - h / 2, py + h, pz}, {px + h / 2, py + h, pz}, {px + h / 2, py, pz}, {px - h / 2, py, pz}};
    smb1_draw(ctx, base, &r->pic, RM_MTX, q, draw_xlu);
}
static void native_proc_dtor(ppc_context *ctx, uint8_t *base) { (void)base; (void)ctx; }
static void native_proc_draw_opa(ppc_context *ctx, uint8_t *base) { proc_draw(ctx, base, ctx->r[3], 0); }
static void native_proc_draw_xlu(ppc_context *ctx, uint8_t *base) { proc_draw(ctx, base, ctx->r[3], 1); }

static void procs_init(void) {
    static int done; if (done) return;
    done = 1;
    rt_register_native(N_PROC_DTOR, native_proc_dtor);
    rt_register_native(N_PROC_DRAW_OPA, native_proc_draw_opa);
    rt_register_native(N_PROC_DRAW_XLU, native_proc_draw_xlu);
    /* vtable: RTTI, 0, dtor, getType, remove, entry, drawOpa, drawXlu */
    const uint32_t vt[8] = {0, 0, N_PROC_DTOR, A_LEAF_GETTYPE, A_LEAF_FREE, A_LEAF_ENTRY, N_PROC_DRAW_OPA, N_PROC_DRAW_XLU};
    for (int i = 0; i < 8; i++) W32(RM_VTABLE + i * 4, vt[i]);
}

/* dAcPy_c::draw: a retro player is drawn by its proc instead of the 3D model */
void hle_fn_80145A60(ppc_context *ctx, uint8_t *base) {
    uint32_t pl = ctx->r[3];
    smb3_stage_player_draw(ctx, base, pl);                                /* (the SMB3 stage draws its level from here) */
    { void smw_stage_player_draw(ppc_context *ctx, uint8_t *base, uint32_t pl); smw_stage_player_draw(ctx, base, pl); }   /* (the SMW stage too) */
    { int smb3_stage_player_hidden(uint32_t pl); if (smb3_stage_player_hidden(pl)) { ctx->r[3] = 1; return; } }   /* (behind SMB3's suit poof) */
    retro_t *r = retro_of(pl);
    if (!r) {
        orig_fn_80145A60(ctx, base);
        { void smb3_stage_player_drawn(ppc_context *ctx, uint8_t *base, uint32_t pl); uint32_t keep = ctx->r[3]; smb3_stage_player_drawn(ctx, base, pl); ctx->r[3] = keep; }   /* (after the model's own draw: its joints this frame's) */
        return;
    }
    if (gcall(ctx, base, A_TEST_FLAG, 2, pl, FLAG_NO_DRAW)) {     /* (as the original: skip a frame) */
        gcall(ctx, base, A_CLEAR_FLAG, 2, pl, FLAG_NO_DRAW);
        ctx->r[3] = 1; return;
    }
    procs_init();
    int n = (int)(r - R);
    if (!r->proc) {
        uint32_t proc = RM_PROC + (uint32_t)n * 0x10;
        W32(proc, RM_VTABLE); W32(proc + 4, 0);
        if (!gcall(ctx, base, A_PROC_SETUP, 3, proc, 0, 0)) { rt_log("retro", "draw proc setup failed"); ctx->r[3] = 1; return; }
        r->proc = proc;
    }
    pick_frame(ctx, base, r, pl);
    r->draw_pending = 1;
    (void)draw_ctx;
    gcall(ctx, base, A_LEAF_ENTRY, 1, r->proc);
    ctx->r[3] = 1;
}

/* ================================================================== player models outside levels
 * Everywhere else a player model is drawn (world map, character select figure, ...) it goes
 * through dPyMdlMng_c::draw. A retro character's model is replaced by its sprite there too: a
 * quad facing the camera, at the model's position and size, facing left or right only
 * (world map: the way it last walked left or right; character select: the way the player last
 * pressed left or right; elsewhere: the model's facing). */
#define MDL_ID          0x150       /* u8: player number (levels, scene 0) or player type (elsewhere) */
#define MDL_SCALE_ID    0x152       /* u8: index of its scale (A_MDL_SCALES) */
#define MDL_MTX         0x0D8       /* MTX34: where it is drawn */
#define MDL_SCENE       0x180       /* dPyMdlMng_c::SceneType_e: 0 level, 1 world map, 2 select figure */
#define A_MDL_SCALES    0x80370DA8u /* float[]: each model's scale in levels */
#define MOD_PY_TYPE     GROW_daPyMng_mPlayerType /* daPyMng_c::mPlayerType[8] (by player) */
#define MOD_PY_MODE     GROW_daPyMng_mPlayerMode /* daPyMng_c::mPlayerMode[8] (by type) */
#define RM_MPROC        (RETRO_MEM + 0x0400)   /* 16 x 0x10: one draw proc per model */
#define RM_MVTABLE      (RETRO_MEM + 0x0140)
#define RM_IDMTX        (RETRO_MEM + 0x02A0)   /* identity MTX34 */
#define N_MPROC_DRAW_OPA 0x80003F0Cu
#define MS_COUNT        16
typedef struct {
    uint32_t mng, proc;
    int pending, scene, type, frame, facing_left, anim_t, have_last, slot;
    float pos[3], k, last[3];        /* model position, size against a level's, last position */
    int m1_on; smb1_mario m1; smb1_picture pic;   /* (SMB1 Mario: his RAM, posed - standing, walking, jumping - and his picture) */
} msprite_t;
static msprite_t MS[MS_COUNT];

/* the player slot a model belongs to when that slot plays SMB1 Mario (-1: not a retro model) */
#define MDL_CHARA_ID    0x151       /* u8: dPyMdlMng_c::ModelType_e (5: Yoshi) */
/* testing (settings.ini retro_mario = 1 / 3): every Mario model is retro too */
static int test_style(void) { int v = rt_setting("retro_mario", 0); return v == 3 ? STYLE_SMB3 : v ? STYLE_SMB1 : 0; }
static int slot_style(int n) { int st = chars_style_of_player(n); return st == STYLE_SMB1 || st == STYLE_SMB3 ? st : test_style(); }
static int smb1_slot_of_model(uint32_t mdl) {
    int id = R8(mdl + MDL_ID), scene = (int)R32(mdl + MDL_SCENE);
    if (R8(mdl + MDL_CHARA_ID) == 5) return -1;                           /* a Yoshi (its +0x150 is its rider's number) */
    if (R32(G_GAME_MODE) == 2) return -1;                                /* (title screen) */
    int test = test_style() != 0 && R8(mdl + MDL_CHARA_ID) == 0;   /* (a Mario model, testing) */
    if (scene == 0) return id < 8 && (chars_is_retro(id) || test) ? id : -1;
    for (int n = 0; n < 8; n++) if ((int)R32(MOD_PY_TYPE + 4 * n) == id && (chars_is_retro(n) || test)) return n;
    return -1;
}
static msprite_t *ms_of(uint32_t mng, int add) {
    for (int i = 0; i < MS_COUNT; i++) if (MS[i].mng == mng) return &MS[i];
    if (!add) return NULL;
    for (int i = 0; i < MS_COUNT; i++) if (!MS[i].mng) { memset(&MS[i], 0, sizeof MS[i]); MS[i].mng = mng; return &MS[i]; }
    return NULL;
}
static void mproc_draw(ppc_context *ctx, uint8_t *base, uint32_t proc) {
    msprite_t *m = NULL;
    for (int i = 0; i < MS_COUNT; i++) if (MS[i].mng && MS[i].proc == proc) m = &MS[i];
    if (!m || !m->pending) return;
    m->pending = 0;
    if (slot_style(m->slot) == STYLE_SMB3) {               /* (SMB3 Mario: standing, walking, jumping - SMB3's frames) */
        int pal, su = smb3_suit_of((int)R32(MOD_PY_MODE + 4 * m->type), &pal);
        sm3sheet_t *s3 = sm3_sheet(su, pal);
        if (!s3 || !camera_mtx(ctx, base)) return;
        static const uint8_t walk[SMB3_SUITS][4] = {{0x3E, 0x3F, 0x3E, 0x3F}, {0x0C, 0x0D, 0x0E, 0x0D}, {0x0C, 0x0D, 0x0E, 0x0D},
            {0x00, 0x01, 0x02, 0x01}, {0x00, 0x01, 0x02, 0x01}, {0x00, 0x01, 0x02, 0x01}, {0x0C, 0x0D, 0x0E, 0x0D}};
        static const uint8_t jump[SMB3_SUITS] = {0x40, 0x4F, 0x4F, 0x50, 0x02, 0x50, 0x4F};
        int f = m->frame == MP_JUMP ? jump[su] : m->frame == MP_IDLE ? walk[su][2] : walk[su][(m->anim_t / 6) & 3];
        float c[12]; for (int i = 0; i < 12; i++) c[i] = RF(RM_MTX + 4 * i);
        float vx = c[0] * m->pos[0] + c[1] * m->pos[1] + c[2] * m->pos[2] + c[3];
        float vy = c[4] * m->pos[0] + c[5] * m->pos[1] + c[6] * m->pos[2] + c[7];
        float vz = c[8] * m->pos[0] + c[9] * m->pos[1] + c[10] * m->pos[2] + c[11] + 2.0f * m->k;
        float hw = SM3_CELL / 2.0f * m->k, h = SM3_CELL * m->k;
        const float q[4][3] = {{vx - hw, vy + h, vz}, {vx + hw, vy + h, vz}, {vx + hw, vy, vz}, {vx - hw, vy, vz}};
        static const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 12; i++) WF(RM_IDMTX + 4 * i, id[i]);
        sm3_draw(ctx, base, s3, f, m->facing_left ? 0 : SMB3_HFLIP, RM_IDMTX, q, 0);
        return;
    }
    if (!camera_mtx(ctx, base)) return;
    /* the position in view space; the quad is upright in it (faces the camera) */
    float c[12]; for (int i = 0; i < 12; i++) c[i] = RF(RM_MTX + 4 * i);
    float vx = c[0] * m->pos[0] + c[1] * m->pos[1] + c[2] * m->pos[2] + c[3];
    float vy = c[4] * m->pos[0] + c[5] * m->pos[1] + c[6] * m->pos[2] + c[7];
    float vz = c[8] * m->pos[0] + c[9] * m->pos[1] + c[10] * m->pos[2] + c[11] + 2.0f * m->k;   /* (a little in front) */
    float hw = 16.0f * m->k, h = 32.0f * m->k;
    const float q[4][3] = {{vx - hw, vy + h, vz}, {vx + hw, vy + h, vz}, {vx + hw, vy, vz}, {vx - hw, vy, vz}};
    static const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    for (int i = 0; i < 12; i++) WF(RM_IDMTX + 4 * i, id[i]);
    smb1_draw(ctx, base, &m->pic, RM_IDMTX, q, 0);
}
static void native_mproc_draw_opa(ppc_context *ctx, uint8_t *base) { mproc_draw(ctx, base, ctx->r[3]); }

/* dPyMdlMng_c::draw */
void hle_draw__11dPyMdlMng_cFv(ppc_context *ctx, uint8_t *base) {
    uint32_t mng = ctx->r[3], mdl = R32(mng + 4);
    if (getenv("RT_TRACE_EXTRA")) {   /* (players 9+: docs/MORE_PLAYERS.md) */
        int pn = mdl ? (int8_t)R8(mdl + 0x150) : -1; static uint64_t t; if (pn >= 8 && g_frames_presented - t >= 30) { t = g_frames_presented; rt_log("players", "player %d's model draws (mng %08X mdl %08X)", pn + 1, mng, mdl); } }
    int slot = mdl && R32(mng + 8) ? smb1_slot_of_model(mdl) : -1;
    msprite_t *m = slot >= 0 ? ms_of(mng, 1) : NULL;
    if (!m) { orig_draw__11dPyMdlMng_cFv(ctx, base); return; }
    procs_init();
    if (!m->proc) {
        static int vt_done;
        if (!vt_done) { vt_done = 1; rt_register_native(N_MPROC_DRAW_OPA, native_mproc_draw_opa);
            const uint32_t vt[8] = {0, 0, N_PROC_DTOR, A_LEAF_GETTYPE, A_LEAF_FREE, A_LEAF_ENTRY, N_MPROC_DRAW_OPA, N_PROC_DRAW_XLU};
            for (int i = 0; i < 8; i++) W32(RM_MVTABLE + i * 4, vt[i]); }
        uint32_t proc = RM_MPROC + (uint32_t)(m - MS) * 0x10;
        W32(proc, RM_MVTABLE); W32(proc + 4, 0);
        if (!gcall(ctx, base, A_PROC_SETUP, 3, proc, 0, 0)) { rt_log("retro", "model draw proc setup failed"); return; }
        m->proc = proc;
        rt_log("retro", "player %d's model (scene %u) drawn as its sprite", slot, R32(mdl + MDL_SCENE));
    }
    m->scene = (int)R32(mdl + MDL_SCENE); m->slot = slot;
    m->type = m->scene == 0 ? (int)R32(MOD_PY_TYPE + 4 * slot) : R8(mdl + MDL_ID);
    if (m->type < 0 || m->type >= 8) m->type = 0;
    /* where: the model matrix's position; its size against the model's size in levels */
    float t[12]; for (int i = 0; i < 12; i++) t[i] = RF(mdl + MDL_MTX + 4 * i);
    float s = sqrtf(t[0] * t[0] + t[4] * t[4] + t[8] * t[8]), ls = RF(A_MDL_SCALES + 4 * R8(mdl + MDL_SCALE_ID));
    m->pos[0] = t[3]; m->pos[1] = t[7]; m->pos[2] = t[11];
    m->k = ls > 0.0001f && s > 0.0001f ? s / ls : 1.0f;
    /* which way: left or right only */
    if (m->scene == 2) {
        m->facing_left = chars_select_facing(slot) < 0;
    } else if (camera_mtx(ctx, base)) {
        float fx = t[2] / s, fy = t[6] / s, fz = t[10] / s;               /* the model's forward (+z) */
        float vfx = RF(RM_MTX) * fx + RF(RM_MTX + 4) * fy + RF(RM_MTX + 8) * fz;
        if (vfx > 0.35f) m->facing_left = 0; else if (vfx < -0.35f) m->facing_left = 1;
    }
    /* picture: walking while it moves, jumping while it rises or falls */
    float dx = 0, dy = 0, dz = 0;
    if (m->have_last) { dx = (m->pos[0] - m->last[0]) / m->k; dy = (m->pos[1] - m->last[1]) / m->k; dz = (m->pos[2] - m->last[2]) / m->k; }
    memcpy(m->last, m->pos, sizeof m->last); m->have_last = 1;
    float hv = sqrtf(dx * dx + dz * dz);
    if (fabsf(dy) > 0.6f && fabsf(dy) > hv) m->frame = MP_JUMP;
    else if (hv > 0.1f) { m->anim_t++; m->frame = MP_WALK; }
    else { m->frame = MP_IDLE; m->anim_t = 0; }
    if (slot_style(slot) != STYLE_SMB3 && smb1m_available()) {   /* (SMB1 Mario: SMB1's pictures for it - walking at his walking speed) */
        int mode = (int)R32(MOD_PY_MODE + 4 * m->type), small = mode == MODE_SMALL || mode == MODE_MINI;
        if (!m->m1_on) { m->m1_on = 1; smb1m_init(&m->m1, small, m->facing_left); }
        if (m->scene == 1) smb1_map_walk(&m->m1, m->facing_left, &m->pic);   /* (NSMBW's world map: small and walking, always - issue #30) */
        else {
        smb1m_set_size(&m->m1, small, 0);
        smb1_pose po = {0};
        po.face_left = m->facing_left; po.in_air = m->frame == MP_JUMP; po.speed = m->frame == MP_WALK ? (m->facing_left ? -0x18 : 0x18) : 0;
        smb1m_pose(&m->m1, &po); smb1m_timers(&m->m1);
        smb1m_graphics(&m->m1, mode == MODE_FIRE ? SMB1_PAL_FIERY : mode == MODE_ICE ? SMB1_PAL_ICE : SMB1_PAL_MARIO, 0, &m->pic);
        char nm[4][24]; smb1m_take_sounds(&m->m1, nm, 4);
        }
    }
    m->pending = 1;
    gcall(ctx, base, A_LEAF_ENTRY, 1, m->proc);
}
/* dPyMdlMng_c::~dPyMdlMng_c: its sprite's draw proc goes with the scene */
void hle___dt__11dPyMdlMng_cFv(ppc_context *ctx, uint8_t *base) {
    msprite_t *m = ms_of(ctx->r[3], 0);
    if (m) memset(m, 0, sizeof *m);
    { void rt_charmdl_mng_dtor(ppc_context *, uint8_t *, uint32_t); rt_charmdl_mng_dtor(ctx, base, ctx->r[3]); }   /* (the Frog's model: rt_charmdl.c) */
    orig___dt__11dPyMdlMng_cFv(ctx, base);
}

/* the world map's effects for a player (landing / footstep smoke, splashes) where a retro
   character's sprite stands: none (its other effects - enemies, events - stay) */
static int map_effect_is_retro(ppc_context *ctx, int name_reg, int pos_reg) {
    static const char *mine[] = {"Wm_cs_mrlandsmoke", "Wm_cs_mrsandlandsmoke", "Wm_cs_comnlandsmoke", "Wm_cs_footsmoke",
                                 "Wm_cs_footsand01", "Wm_cs_footsand02", "Wm_cs_footsoil", "Wm_cs_footice",
                                 "Wm_cs_jumpwater", "Wm_cs_landwater", NULL};
    uint32_t np = ctx->r[name_reg], pp = pos_reg ? ctx->r[pos_reg] : 0;
    char nm[32] = ""; int i;
    if (np < 0x80000000u || np >= 0x81800000u) return 0;
    for (i = 0; i < 31 && R8(np + i); i++) nm[i] = (char)R8(np + i); nm[i] = 0;
    int ok = 0; for (i = 0; mine[i]; i++) if (!strcmp(nm, mine[i])) ok = 1;
    if (!ok) return 0;
    for (i = 0; i < MS_COUNT; i++) {
        msprite_t *m = &MS[i];
        if (!m->mng || m->scene != 1) continue;
        if (pp < 0x80000000u) return 1;                                 /* (no position: a retro character is on the map) */
        float dx = RF(pp) - m->pos[0], dy = RF(pp + 4) - m->pos[1], dz = RF(pp + 8) - m->pos[2], r = 40.0f * (m->k > 0 ? m->k : 1);
        if (dx * dx + dy * dy + dz * dz < r * r) return 1;
    }
    return 0;
}

/* (SMB3Disassembly/port/smb3_stage.c) SMB3 Mario in the SMB3 stage: his tail attack's counter
   (Player_TailAttack; -1: not SMB3 Mario), his power meter (Player_Power) and flight time */
int retro_smb3_tail(uint32_t pl) { retro_t *r = retro_of(pl); return r && r->style == STYLE_SMB3 ? r->s3.Player_TailAttack : -1; }
int retro_smb3_power(uint32_t pl, int *flying) {
    retro_t *r = retro_of(pl); if (!r || r->style != STYLE_SMB3) { if (flying) *flying = 0; return 0; }
    if (flying) *flying = r->s3.Player_FlyTime;
    return r->s3.Player_Power;
}
