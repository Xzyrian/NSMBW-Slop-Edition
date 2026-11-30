/* smb3_stage_fortress.inc - the fortresses' objects (included by smb3_stage_enemies.inc).
 *
 * World 1's tower (and the others) has: Podoboos ($9E), Rotodiscs ($5A / $5B), Dry Bones ($3F),
 * and Boom Boom ($4B) with his (?) ball ($4A). From the disassembly:
 *  - Podoboo (prg005 ObjInit_Podoboo / ObjNorm_Podoboo): starts 8 to the right; its Y kept (Var5).
 *    While its Timer runs it is hidden and does nothing (Objects_SprHVis = Timer). Falling, it meets
 *    TILE2_LAVATOP ($94) at its feet: Podoboo_YVelByHeight by its height above the lava ((Y - Var5)
 *    / 16) - from $11 on, -$80 with that much more in Timer3 (no gravity while it runs) - and it
 *    hides $40-$7F frames (RandomN & $3F | $40). Otherwise Y velocity applied (no limit), +2 while
 *    rising or under $70 (once Timer3 is out). Frames 0-2 every 4 ticks; turned upside down while
 *    falling; Object_ShakeAndDrawMirrored (ObjP9E: $8D, $8F, $B5 - bank $12 as PatTable_BankSel+4,
 *    OPTS_SETPT5; PAL1). Player_HitEnemy with OA3_NOTSTOMPABLE: touching it hurts. OAT_FIREIMMUNITY
 *    (a fireball poofs on it), OA3_TAILATKIMMUNE. Not done: Podoboo_Splash (the lava's splash).
 *  - Rotodisc (prg003 ObjInit_RotoDiscDualCW / CCW, ObjNorm_RotoDisc, RotoDiscSpin): its column and
 *    row are the middle it circles. It starts $30 to the left, X velocity 0, Y velocity -$28 (the
 *    clockwise one; Y + 3) or +$28 (the other; Y - 2). Var4 6: each frame both velocities applied
 *    (no limit), and every other frame each moves 2 towards its target (+$28 or -$28, the read
 *    past RotoDisc_VelLimits into PRG003_B9C6), the target turning round as it's reached - a
 *    circle about 50 pixels out. Frame 0 / 1 each tick ($99 $9B / $9D $9F, bank $12 as +4), its
 *    palette cycling (Objects_ColorCycle = Counter_1 / 4: palette (that - 1) & 3 each frame).
 *    OA3_NOTSTOMPABLE (touching it hurts), OAT_WEAPONIMMUNITY (fireballs go through),
 *    OAT_HITNOTKILL (a shell doesn't kill it), OA3_TAILATKIMMUNE.
 *  - Dry Bones (prg002 ObjInit_TowardsPlayer, ObjNorm_DryBones, ObjHit_DryBones): faces the Player;
 *    Enemy_CollideWithWorld each frame (Object_Move; a ceiling: Y velocity 8; a wall turns it; the
 *    ground). Walking (Var5 0): X velocity 8 the way it faces (DryBones_XVelConveyor, no conveyor),
 *    frame 0 / 1 by Counter_1 & 4 on the ground; it walks off ledges. ObjHit_DryBones: the Player
 *    on its head - it crumbles (Var5 9, X velocity 0; the Player bounced -$40, SND_LEVELCRUMBLE,
 *    Kill_Tally's points); else Player_GetHurt; nothing while it's in a heap. In a heap: each time
 *    its Timer runs out, Var5 - 1 - DryBones_ReassembleFrames / _Timers by it (the long $FF wait in
 *    frame 3), at 0 up again facing the Player. Drawn: frames 0 / 1 Object_Draw16x32Sprite 16 up
 *    (ObjP3F's first 8), frames 2 / 3 Object_Draw24x16Sprite ($D1 $D3 $D5 / $F9 $DD $DF; 8 to the left
 *    unless it faces right), the head's sprite bobbing by DryBones_HeadYOff[Var5]. PAL2, bank $13 as
 *    PatTable_BankSel+5 (OPTS_SETPT6). OAT_FIREIMMUNITY, OA3_TAILATKIMMUNE; a shell or a star kills it.
 */

#define OBJ_PODOBOO       0x9E
#define OBJ_ROTODISC_CW   0x5A
#define OBJ_ROTODISC_CCW  0x5B
#define OBJ_DRYBONES      0x3F
static int obj_rotodisc(int id) { return id == OBJ_ROTODISC_CW || id == OBJ_ROTODISC_CCW; }
static int obj_fortress(int id) { return id == OBJ_PODOBOO || obj_rotodisc(id) || id == OBJ_DRYBONES; }
static int obj_notstompable(int id) { return id == OBJ_PODOBOO || obj_rotodisc(id); }   /* (OA3_NOTSTOMPABLE: a stomp hurts) */
static int obj_tailimmune(int id) { return id == OBJ_PODOBOO || obj_rotodisc(id) || id == OBJ_DRYBONES; }   /* (OA3_TAILATKIMMUNE) */
static int obj_fireimmune(int id) { return id == OBJ_PODOBOO || id == OBJ_DRYBONES; }  /* (OAT_FIREIMMUNITY: the fireball poofs on it) */
static int obj_weaponimmune(int id) { return obj_rotodisc(id); }                        /* (OAT_WEAPONIMMUNITY: fireballs go through it) */
static int obj_hitnotkill(int id) { return obj_rotodisc(id); }                          /* (OAT_HITNOTKILL: a shell doesn't kill it) */

/* -- the pictures: 8 x 16 halves, made at level load when the level has these objects -- */
/* (pattern, palette, the bank for $80-$BF - PatTable_BankSel+4, OPTS_SETPT5 - and for $C0-$FF -
   +5, OPTS_SETPT6 -, as the object sets them; 0: the level's) */
static const uint8_t FT_PAT[]  = {0x8D, 0x8F, 0xB5,                                              /* the Podoboo (ObjP9E), PAL1 */
                                  0x99, 0x9B, 0x9D, 0x9F, 0x99, 0x9B, 0x9D, 0x9F, 0x99, 0x9B, 0x9D, 0x9F, 0x99, 0x9B, 0x9D, 0x9F,   /* the Rotodisc (ObjP5A), each palette */
                                  0xC1, 0xC3, 0xC5, 0xC7, 0xC9, 0xCB, 0xCD, 0xCF, 0xD1, 0xD3, 0xD5, 0xF9, 0xDD, 0xDF};   /* Dry Bones (ObjP3F), PAL2 */
static const uint8_t FT_PAL[]  = {1, 1, 1,  0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,  2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};
static const uint8_t FT_BANK[sizeof FT_PAT] = {0x12, 0x12, 0x12,  0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12};   /* (the rest 0: the level's) */
static const uint8_t FT_BANK5[sizeof FT_PAT] = {[19] = 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13};
#define NFT ((int)sizeof FT_PAT)
static int ft_slot0 = -1;
static int ft_of(uint8_t pat, int pal) { for (int i = 0; i < NFT; i++) if (FT_PAT[i] == pat && FT_PAL[i] == pal) return i; return -1; }
static int ft_level_has(const uint8_t *wram) {
    return list_has(wram, OBJ_PODOBOO) || list_has(wram, OBJ_ROTODISC_CW) || list_has(wram, OBJ_ROTODISC_CCW) || list_has(wram, OBJ_DRYBONES) || (getenv("SMB3_STAGE_TEST_OBJ") && obj_fortress((int)strtol(getenv("SMB3_STAGE_TEST_OBJ"), NULL, 16)));
}
static void ft_render(int *slot, const uint8_t *chr, uint32_t nchr, const uint8_t *ram, const uint8_t *wram) {
    ft_slot0 = -1;
    if (!ft_level_has(wram)) return;
    if (*slot + (NFT + 1) / 2 > (TEX_H_MAX / 16) * 16) { rt_log("smb3", "fortress: no room for the pictures"); return; }
    ft_slot0 = *slot;
    for (int f = 0; f < NFT; f++) {
        int sl = *slot + (f >> 1), xo = (f & 1) * 8; uint8_t n = FT_PAT[f];
        for (int y = 0; y < 16; y++) {
            uint16_t a = (uint16_t)((n & 1) * 0x1000 + ((n & 0xFE) + (y >> 3)) * 16 + (y & 7));
            int bi = a >= 0x1000 ? (a - 0x1000) >> 10 : -1;
            uint8_t bank = bi < 0 ? (uint8_t)((ram[0x719 + (a >> 11)] & 0xFE) | ((a >> 10) & 1)) : bi == 2 && FT_BANK[f] ? FT_BANK[f] : bi == 3 && FT_BANK5[f] ? FT_BANK5[f] : ram[0x71B + bi];
            const uint8_t *c = chr + (size_t)(bank % nchr) * 0x400 + (a & 0x3FF);
            for (int x = 0; x < 8; x++) {
                int p = ((c[0] >> (7 - x)) & 1) | (((c[8] >> (7 - x)) & 1) << 1);
                atlas[((sl / 16) * 16 + y) * 256 + (sl % 16) * 16 + xo + x] = p ? ppu_rgb(ppu_peek_pal(16 + FT_PAL[f] * 4 + p)) : 0;
            }
        }
    }
    *slot += (NFT + 1) / 2;
    rt_log("smb3", "fortress: the objects' pictures made (sprite palettes %02X %02X %02X / %02X %02X %02X / %02X %02X %02X / %02X %02X %02X)",
           ppu_peek_pal(17), ppu_peek_pal(18), ppu_peek_pal(19), ppu_peek_pal(21), ppu_peek_pal(22), ppu_peek_pal(23), ppu_peek_pal(25), ppu_peek_pal(26), ppu_peek_pal(27), ppu_peek_pal(29), ppu_peek_pal(30), ppu_peek_pal(31));
}
static void ft_quad(uint8_t pat, int pal, int x, int y, int hf, int vf, float z) {   /* (an 8 x 16 sprite at level pixel x, y) */
    int h = ft_slot0 < 0 ? -1 : ft_of(pat, pal);
    if (h < 0) { quad(0, 0, 0, 0, 0, 0, 0, 0, 0); return; }
    int sl = ft_slot0 + (h >> 1);
    float u0 = (sl % 16) * 16 / 256.0f + (h & 1) * 8 / 256.0f, v0 = (sl / 16) * 16 / (float)tex_h, u1 = u0 + 8 / 256.0f, v1 = v0 + 16 / (float)tex_h;
    if (hf) { float t = u0; u0 = u1; u1 = t; }
    if (vf) { float t = v0; v0 = v1; v1 = t; }
    quad(L.lx + x, -(L.ly + y), L.lx + x + 8, -(L.ly + y + 16), z, u0, v0, u1, v1);
}

/* -- the Podoboo -- */
static const int8_t Podoboo_YVelByHeight[22] = {-0x10, -0x24, -0x30, -0x38, -0x40, -0x48, -0x4E, -0x54, -0x5A, -0x60, -0x66, -0x6A, -0x6E, -0x74, -0x78, -0x7C, -0x80,
                                                0x04, 0x08, 0x0C, 0x10, 0x14};
#define TILE2_LAVATOP 0x94
static void podoboo_init(obj_t *o) { o->x += 8; o->var5 = o->y; o->pal = 1; }
static void norm_podoboo(obj_t *o) {
    if (o->timer) return;                                               /* (hidden in the lava) */
    hit_players(o);                                                     /* (Player_HitEnemy) */
    o->flip = o->yvel < 0 ? 0 : SPR_VFLIP;
    if (!(counter1 & 3) && ++o->frame == 3) o->frame = 0;
    if (o->yvel >= 0) {                                                 /* (falling: the lava at its feet - Object_WorldDetectN1's Object_TileFeet2) */
        int fx = o->x + 8, fy = o->y + 16;
        uint8_t t = (fx >= 0 && fy >= 0 && fx < L.w * 16 && fy < LH * 16) ? L.tile[(fy >> 4) * L.w + (fx >> 4)] : 0;
        if (t == TILE2_LAVATOP) {
            int h = (o->y - o->var5) >> 4; if (h < 0) h = 0; if (h > 21) h = 21;
            int v = Podoboo_YVelByHeight[h];
            if (v >= 0) { o->timer3 = v; v = -0x80; }                   /* (higher still: -$80 for longer) */
            o->yvel = v; o->yfrac = 0;
            o->timer = (bt_rand() & 0x3F) | 0x40;                       /* (hides $40-$7F frames) */
            return;
        }
    }
    apply_yvel(o);                                                      /* (Object_ApplyYVel_NoLimit) */
    if (!o->timer3 && (o->yvel < 0 || o->yvel < 0x70)) o->yvel += 2;
}
static void podoboo_draw(const obj_t *o, int x, float z) {           /* Object_ShakeAndDrawMirrored (2 quads) */
    static const uint8_t pat[3] = {0x8D, 0x8F, 0xB5};
    if (o->timer) { quad(0, 0, 0, 0, 0, 0, 0, 0, 0); quad(0, 0, 0, 0, 0, 0, 0, 0, 0); return; }
    int vf = (o->flip & SPR_VFLIP) != 0; uint8_t p = pat[o->frame % 3];
    ft_quad(p, 1, x, o->y, 0, vf, z); ft_quad(p, 1, x + 8, o->y, 1, vf, z);
}

/* -- the Rotodisc -- */
static void rotodisc_init(obj_t *o) {             /* ObjInit_RotoDiscDualCW / CCW */
    int cw = o->id == OBJ_ROTODISC_CW, dy = cw ? 3 : -2;
    o->yvel = cw ? -0x28 : 0x28; o->xvel = 0; o->xfrac = o->yfrac = 0;
    o->x -= 0x30; o->y += dy;
    o->var1 = 0; o->var2 = 0; o->var3 = 0;        /* (var1 / var2: Objects_TargetingXVal / YVal) */
    o->pal = 1;
}
static void rotodisc_axis(int *v, int *targ) {    /* (RotoDiscSpin with Var4 6: RotoDisc_VelLimits / VelAccels at 8 + the target) */
    static const int lim[2] = {0x28, -0x28}, acc[2] = {2, -2};
    int i = *targ & 1;
    if (*v == lim[i]) { *targ ^= 1; i ^= 1; }
    *v += acc[i];
}
static void norm_rotodisc(obj_t *o) {
    apply_xvel(o); apply_yvel(o);                                       /* (Object_ApplyXVel, Object_ApplyYVel_NoLimit) */
    if (!(++o->var3 & 1)) { rotodisc_axis(&o->xvel, &o->var1); rotodisc_axis(&o->yvel, &o->var2); }
    hit_players(o);                                                     /* (Player_HitEnemy: OA3_NOTSTOMPABLE) */
    o->frame = counter1 & 1;
}
static void rotodisc_draw(const obj_t *o, int x, float z) {           /* Object_ShakeAndDraw (2 quads): its palette by the colour cycle */
    int pal = ((counter1 >> 2) - 1) & 3; const uint8_t *p = o->frame ? (const uint8_t[]){0x9D, 0x9F} : (const uint8_t[]){0x99, 0x9B};
    ft_quad(p[0], pal, x, o->y, 0, 0, z); ft_quad(p[1], pal, x + 8, o->y, 0, 0, z);
}

/* -- Dry Bones -- */
static const uint8_t DryBones_ReassembleFrames[8] = {0x01, 0x02, 0x03, 0x03, 0x03, 0x03, 0x03, 0x02};
static const uint8_t DryBones_ReassembleTimers[8] = {0x10, 0x0A, 0x06, 0x06, 0x06, 0x06, 0xFF, 0x0A};
static const int8_t DryBones_HeadYOff[9] = {0, 0, 0, -1, -2, -1, 0, 0, 0};
static void drybones_hit(obj_t *o, int n) {      /* (Object_HitTestRespond -> ObjHit_DryBones, one player) */
    if (!intersect(pl_box(n), obj_box(o))) return;
    if (pp[n].star) { enemy_kill(o, n, 1); kill_tally[n]++; return; }   /* (Player_StarInv: it dies) */
    if (o->var5) return;                                                /* (in a heap: nothing) */
    if (pp[n].y <= o->y - 19 && (pp[n].yvel >= 0 || kill_tally[n])) {   /* (the Player on its head) */
        o->var5 = 9; o->xvel = 0; o->timer = 0;
        pl_bounce(n); sfx_level2(SFX2_CRUMBLE);
        obj_score(o, kill_tally[n], n); kill_tally[n]++;
        rt_log("smb3", "enemy: player %d crumbles Dry Bones", n + 1);
        return;
    }
    if (pp[n].noharm || pp[n].star) return;
    pl_hurt(n);
}
static void norm_drybones(obj_t *o, int self) {
    if (!o->var5) o->xvel = (o->flip & SPR_HFLIP) ? 8 : -8;
    obj_move2(o);                                                       /* (Enemy_CollideWithWorld) */
    if (o->det & 8) o->yvel = 8;
    if ((o->det & 3) && o->xvel) about_face(o);
    if (o->det & 4) hit_ground(o);
    for (int n = 0; n < 8; n++) if (pp[n].on && !wb_hidden(n) && !pipe_hidden(n)) drybones_hit(o, n);
    if (o->state != OS_NORMAL) return;
    if (!o->var5) {
        bump_off_others(o, self);
        if (o->det & 4) o->frame = (counter1 & 4) ? 1 : 0;
        return;
    }
    if (o->timer) return;                                               /* (a heap: its pieces by the timer) */
    if (--o->var5 == 0) { o->flip = xdiff(o, near_pl(o)) == 0 ? SPR_HFLIP : 0; o->frame = 0; rt_log("smb3", "enemy: Dry Bones up again"); return; }
    o->frame = DryBones_ReassembleFrames[o->var5 - 1]; o->timer = DryBones_ReassembleTimers[o->var5 - 1];
}
static void drybones_draw(const obj_t *o, int x, float z) {           /* (3 quads; 4 standing) */
    static const uint8_t P[14] = {0xC1, 0xC3, 0xC5, 0xC7, 0xC9, 0xCB, 0xCD, 0xCF, 0xD1, 0xD3, 0xD5, 0xF9, 0xDD, 0xDF};
    int hf = (o->flip & SPR_HFLIP) != 0, vf = (o->flip & SPR_VFLIP) != 0, f = o->frame;
    if (o->var5 && f < 2) f = 2;                                       /* (the first frames of the heap: frame 2 till its timer sets one) */
    if (f < 2 || o->state != OS_NORMAL) {                               /* Object_Draw16x32Sprite, 16 up: the top pair and the bottom pair */
        if (f > 1) f = 0;
        const uint8_t *top = P + f * 4, *bot = P + f * 4 + 2;
        if (vf) { const uint8_t *t = top; top = bot; bot = t; }
        int y = o->y - 16;
        ft_quad(hf ? top[1] : top[0], 2, x, y, hf, vf, z); ft_quad(hf ? top[0] : top[1], 2, x + 8, y, hf, vf, z);
        ft_quad(hf ? bot[1] : bot[0], 2, x, y + 16, hf, vf, z); ft_quad(hf ? bot[0] : bot[1], 2, x + 8, y + 16, hf, vf, z);
        return;
    }
    const uint8_t *p = P + (f == 2 ? 8 : 11);                           /* Object_Draw24x16Sprite: 8 to the left facing left */
    int x0 = hf ? x : x - 8, head = hf ? 2 : 0, hy = DryBones_HeadYOff[o->var5 > 8 ? 8 : o->var5];
    for (int k = 0; k < 3; k++) {
        uint8_t pat = hf ? p[2 - k] : p[k];
        ft_quad(pat, 2, x0 + k * 8, o->y + (k == head ? hy : 0), hf, 0, z);
    }
    quad(0, 0, 0, 0, 0, 0, 0, 0, 0);
}
