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
 *  - Boom Boom (prg003 ObjInit_BoomBoom, ObjNorm_BoomBoom, BoomBoom_HitTest / _Draw / _Death): his Y Hi
 *    in the level is Var4 (the lock Map_DoFortressFX busts), then Y Hi 1; HitCount 37 (fireballs:
 *    he dies at $20 - five). Var5 his state: 0 crouched in his spiky shell (frame 7) till the screen
 *    has come round to his room (Horz_Scroll < 7 - here: his 256-wide room in NSMBW's view) with
 *    the Player on the ground - MUS2B_BOSS, then getting up (Var6 $2F: BoomBoom_GetupFrames by Var6 /
 *    8, a hop -$2D towards the Player at $10); 2 running (towards the Player +-$10 every 64 Var1, into
 *    his shell and sliding +-$20 when Var1 wraps), 3 jumping (tensed $30 ticks in World 1 - $18
 *    elsewhere - then -$60 towards the Player, X applied twice in the air), 4 running faster (World
 *    1: +-$18 towards the Player every 32 ticks on the ground). Frames 0-5 every 4 Var3; Object_Move
 *    with tile group 2; walls and his screen's edges (Sprite X < 8, >= 224) turn him.
 *    Player_HitEnemy as a giant: from 8 above, falling, a stomp - on his shell (frame 7) it hurts,
 *    else the squish, 1000 / 2000 / 4000, the Player bounced -$30, the next state, squashed $30
 *    ticks (frames 8 / 9) then up again; the third stomp - or the fifth fireball - he dies (frame 8,
 *    his palette cycling by his Timer: $80 / $50), then he's the (?) ball: X + 8, Y velocity -$38,
 *    SND_LEVELBABOOM, the clock stopped, eight explosion stars (Star_Vel, $73 by the frame counter
 *    and the star's slot, slower as each one's $3F timer runs down). Killed otherwise (a star, a
 *    shell) the ball comes at $70 of his screen. OA3_TAILATKIMMUNE. Not done: the scroll lock, the
 *    flying Boom Boom ($4C), Object_BumpBlocks off the ceiling, the ice level's sliding (Var2).
 *  - The (?) ball (ObjNorm_BoomBoomQBall): Object_Move, the floor only at $70 and below on its
 *    screen, a bounce at a quarter; the Player touching it while it's not rising takes it -
 *    MUS1_BOSSVICTORY, it's gone, the time left into the score (DoTimeBonus), $40 ticks, then
 *    Map_DoFortressFX = Var4, Map_ReturnStatus 0, Level_ExitToMap. OAT_FIREIMMUNITY, HITNOTKILL.
 */

#define OBJ_PODOBOO       0x9E
#define OBJ_ROTODISC_CW   0x5A
#define OBJ_ROTODISC_CCW  0x5B
#define OBJ_DRYBONES      0x3F
#define OBJ_BOOMBOOMQBALL 0x4A
#define OBJ_BOOMBOOM      0x4B                    /* (OBJ_BOOMBOOMJUMP; $4C, the flying one, is Worlds 2+) */
static int obj_rotodisc(int id) { return id == OBJ_ROTODISC_CW || id == OBJ_ROTODISC_CCW; }
static int obj_boomboom(int id) { return id == OBJ_BOOMBOOM || id == OBJ_BOOMBOOMQBALL; }
static int obj_fortress(int id) { return id == OBJ_PODOBOO || obj_rotodisc(id) || id == OBJ_DRYBONES || obj_boomboom(id); }
static int obj_notstompable(int id) { return id == OBJ_PODOBOO || obj_rotodisc(id); }   /* (OA3_NOTSTOMPABLE: a stomp hurts) */
static int obj_tailimmune(int id) { return id == OBJ_PODOBOO || obj_rotodisc(id) || id == OBJ_DRYBONES || obj_boomboom(id); }   /* (OA3_TAILATKIMMUNE) */
static int obj_fireimmune(int id) { return id == OBJ_PODOBOO || id == OBJ_DRYBONES || id == OBJ_BOOMBOOMQBALL; }  /* (OAT_FIREIMMUNITY: the fireball poofs on it) */
static int obj_weaponimmune(int id) { return obj_rotodisc(id); }                        /* (OAT_WEAPONIMMUNITY: fireballs go through it) */
static int obj_hitnotkill(int id) { return obj_rotodisc(id) || id == OBJ_BOOMBOOMQBALL; }   /* (OAT_HITNOTKILL: a shell doesn't kill it) */

/* -- the pictures: 8 x 16 halves, made at level load when the level has these objects -- */
/* (each: its group - the same pattern and palette can be another object's from another bank -,
   pattern, palette, the bank for $80-$BF - PatTable_BankSel+4, OPTS_SETPT5 - and for $C0-$FF -
   +5, OPTS_SETPT6 -, as the object sets them; 0: the level's) */
enum { FTG_FORT, FTG_BOOM, FTG_QBALL, FTG_STAR };
#define FT_MAX 128
static uint8_t FT_GRP[FT_MAX], FT_PAT[FT_MAX], FT_PAL[FT_MAX], FT_BANK[FT_MAX], FT_BANK5[FT_MAX];
static int NFT;
static void ft_add(int grp, const uint8_t *p, int n, int pal, uint8_t b4, uint8_t b5) {
    for (int i = 0; i < n && NFT < FT_MAX; i++, NFT++) { FT_GRP[NFT] = (uint8_t)grp; FT_PAT[NFT] = p[i]; FT_PAL[NFT] = (uint8_t)pal; FT_BANK[NFT] = b4; FT_BANK5[NFT] = b5; }
}
static const uint8_t BoomBoom_Pats[41] = {0x81, 0x83, 0x85, 0x87, 0x89, 0x8B, 0x8D, 0x8F, 0x91, 0x93, 0x95, 0x99, 0x9B, 0x9D, 0x9F, 0xA1, 0xA3, 0xA5, 0xA7, 0xA9, 0xAB, 0xAD,
                                          0xC1, 0xC3, 0xC5, 0xC7, 0xC9, 0xCB, 0xCD, 0xCF, 0xD1, 0xD3, 0xD5, 0xD9, 0xDB, 0xDD, 0xDF, 0xE7, 0xE9, 0xEB, 0xED};   /* (ObjP4B's and his arms', $71 - nothing - left out) */
static void ft_build(void) {
    if (NFT) return;
    ft_add(FTG_FORT, (const uint8_t[]){0x8D, 0x8F, 0xB5}, 3, 1, 0x12, 0);                                       /* the Podoboo (ObjP9E), PAL1 */
    for (int pal = 0; pal < 4; pal++) ft_add(FTG_FORT, (const uint8_t[]){0x99, 0x9B, 0x9D, 0x9F}, 4, pal, 0x12, 0);   /* the Rotodisc (ObjP5A), each palette */
    ft_add(FTG_FORT, (const uint8_t[]){0xC1, 0xC3, 0xC5, 0xC7, 0xC9, 0xCB, 0xCD, 0xCF, 0xD1, 0xD3, 0xD5, 0xF9, 0xDD, 0xDF}, 14, 2, 0, 0x13);   /* Dry Bones (ObjP3F), PAL2 */
    ft_add(FTG_BOOM, BoomBoom_Pats, 41, 3, 0x4D, 0x33);                                                         /* Boom Boom (ObjP4B, BoomBoom_Pattern*), PAL3 */
    for (int pal = 0; pal < 3; pal++) ft_add(FTG_BOOM, (const uint8_t[]){0xE7, 0xE9, 0xDF, 0xEB}, 4, pal, 0x4D, 0x33);   /* (his dying frame 8 in the other palettes: Objects_ColorCycle) */
    ft_add(FTG_QBALL, (const uint8_t[]){0xBD, 0xBF}, 2, 1, 0x13, 0);                                           /* the (?) ball (ObjP4A), PAL1 */
    for (int pal = 0; pal < 4; pal++) ft_add(FTG_STAR, (const uint8_t[]){0x73}, 1, pal, 0, 0);                  /* the explosion's stars (SObj_ExplodeStar), each palette */
}
static int ft_slots(void) { ft_build(); return ((NFT + 1) / 2 + 15) / 16 * 16; }   /* (the slots kept for them: smb3_stage.c) */
static int ft_slot0 = -1;
static int ft_of(int grp, uint8_t pat, int pal) { for (int i = 0; i < NFT; i++) if (FT_GRP[i] == grp && FT_PAT[i] == pat && FT_PAL[i] == pal) return i; return -1; }
static int ft_level_has(const uint8_t *wram) {
    return list_has(wram, OBJ_PODOBOO) || list_has(wram, OBJ_ROTODISC_CW) || list_has(wram, OBJ_ROTODISC_CCW) || list_has(wram, OBJ_DRYBONES) || list_has(wram, OBJ_BOOMBOOM) || (getenv("SMB3_STAGE_TEST_OBJ") && obj_fortress((int)strtol(getenv("SMB3_STAGE_TEST_OBJ"), NULL, 16)));
}
static void ft_render(int *slot, const uint8_t *chr, uint32_t nchr, const uint8_t *ram, const uint8_t *wram) {
    ft_slot0 = -1;
    if (!ft_level_has(wram)) return;
    ft_build();
    if (*slot + (NFT + 1) / 2 > (TEX_H_MAX / 16) * 16) { rt_log("smb3", "fortress: no room for the pictures (slot %d, %d needed)", *slot, (NFT + 1) / 2); return; }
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
    rt_log("smb3", "fortress: the objects' pictures made (%d, slots %d-%d; sprite palettes %02X %02X %02X / %02X %02X %02X / %02X %02X %02X / %02X %02X %02X)", NFT, ft_slot0, *slot - 1,
           ppu_peek_pal(17), ppu_peek_pal(18), ppu_peek_pal(19), ppu_peek_pal(21), ppu_peek_pal(22), ppu_peek_pal(23), ppu_peek_pal(25), ppu_peek_pal(26), ppu_peek_pal(27), ppu_peek_pal(29), ppu_peek_pal(30), ppu_peek_pal(31));
}
static void ft_quadg(int grp, uint8_t pat, int pal, int x, int y, int hf, int vf, float z) {   /* (an 8 x 16 sprite at level pixel x, y) */
    int h = ft_slot0 < 0 ? -1 : ft_of(grp, pat, pal);
    if (h < 0) { quad(0, 0, 0, 0, 0, 0, 0, 0, 0); return; }
    int sl = ft_slot0 + (h >> 1);
    float u0 = (sl % 16) * 16 / 256.0f + (h & 1) * 8 / 256.0f, v0 = (sl / 16) * 16 / (float)tex_h, u1 = u0 + 8 / 256.0f, v1 = v0 + 16 / (float)tex_h;
    if (hf) { float t = u0; u0 = u1; u1 = t; }
    if (vf) { float t = v0; v0 = v1; v1 = t; }
    quad(L.lx + x, -(L.ly + y), L.lx + x + 8, -(L.ly + y + 16), z, u0, v0, u1, v1);
}
static void ft_quad(uint8_t pat, int pal, int x, int y, int hf, int vf, float z) { ft_quadg(FTG_FORT, pat, pal, x, y, hf, vf, z); }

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

/* -- Boom Boom ($4B) and his (?) ball ($4A) -- */
static const int8_t BoomBoom_TowardsPlayerXVel[2] = {0x10, -0x10};
static const int8_t BoomBoom_FinalAttackXVel[4] = {0x20, -0x20, 0x18, -0x18};   /* (the last two: World 1's) */
static const uint8_t BoomBoom_GetupFrames[16] = {0x0A, 0x06, 0x07, 0x07, 0x07, 0x07, 0x06, 0x0A, 0x10, 0x14, 0x15, 0x15, 0x15, 0x15, 0x14, 0x10};
static const uint8_t ObjP4B[88] = {0xC1, 0xC1, 0xCF, 0xCD, 0xC1, 0xC1, 0xC5, 0xC7, 0xC1, 0xC1, 0xCF, 0xCD, 0xC1, 0xC1, 0xC5, 0xC7, 0xC1, 0xC1, 0xCF, 0xCD, 0xC1, 0xC1, 0xC5, 0xC7,
                                   0xD3, 0xD3, 0xED, 0xED, 0xD9, 0xD9, 0xDD, 0xDD, 0x71, 0x71, 0xE7, 0xE9, 0x71, 0x71, 0xE9, 0xE7, 0xC1, 0xC1, 0xC7, 0xC7, 0xC1, 0xC1, 0xC5, 0xC5,
                                   0x81, 0x81, 0x85, 0x87, 0x81, 0x81, 0x8D, 0x8F, 0x89, 0x89, 0x91, 0x93, 0x81, 0x81, 0x87, 0x85, 0x81, 0x81, 0x8F, 0x8D, 0x89, 0x89, 0x93, 0x91,
                                   0x71, 0x71, 0xAD, 0x99, 0x71, 0x71, 0x9D, 0x9F, 0xA1, 0xA1, 0xA5, 0xA5, 0xA7, 0xA7, 0xAB, 0xAB};
static const uint8_t BoomBoom_PatternLeft[22]  = {0xC9, 0xD1, 0xC3, 0xC3, 0xCB, 0xC9, 0xD5, 0xDB, 0xDF, 0xEB, 0xC3, 0xC3, 0x83, 0x8B, 0x71, 0x83, 0x8B, 0x71, 0x95, 0x9B, 0xA3, 0xA9};
static const uint8_t BoomBoom_PatternRight[22] = {0xC3, 0xCB, 0xC9, 0xC9, 0xD1, 0xC3, 0xD5, 0xDB, 0xEB, 0xDF, 0xC3, 0xC3, 0x83, 0x8B, 0x71, 0x83, 0x8B, 0x71, 0x95, 0x9B, 0xA3, 0xA9};
static const uint8_t BoomBoom_SprYOffArmLeft[22]  = {8, 16, 16, 16, 16, 8, 16, 16, 16, 16, 16, 16, 8, 16, 16, 8, 16, 16, 16, 16, 16, 16};
static const uint8_t BoomBoom_SprYOffArmRight[22] = {16, 16, 8, 8, 16, 16, 16, 16, 16, 16, 16, 16, 8, 16, 16, 8, 16, 16, 16, 16, 16, 16};
static int bb_world1(void) { return nes_ram_ptr()[SMB3_World_Num] == 0; }
static int bb_toward(const obj_t *o) { return xdiff(o, near_pl(o)); }   /* (Level_ObjCalcXDiffs: 0 - the Player to his right) */

/* the explosion's stars (Explode_Stars: eight SOBJ_EXPLOSIONSTAR; SObj_ExplodeStar) */
#define NSTAR 8
static struct { int on, x, y, xf, yf, xvel, yvel, timer; } stars[NSTAR];
static void ft_reset(void) { memset(stars, 0, sizeof stars); }
static void stars_start(int x, int y) {
    static const int8_t Star_Vel[8] = {-0x20, -0x17, 0x00, 0x17, 0x20, 0x17, 0x00, -0x17};
    for (int k = 0; k < NSTAR; k++) {
        stars[k].on = 1; stars[k].x = x; stars[k].y = y; stars[k].xf = stars[k].yf = 0; stars[k].timer = 0x3F;
        stars[k].yvel = Star_Vel[k]; stars[k].xvel = Star_Vel[(k + 2) & 7];
    }
}
static void ft_frame(void) {                    /* (each frame, after the objects) */
    static const uint8_t ExplodeStar_VelMask[4] = {7, 3, 1, 0};
    for (int k = 0; k < NSTAR; k++) {
        if (!stars[k].on) continue;
        if (!stars[k].timer) { stars[k].on = 0; continue; }              /* (SpecialObj_Remove) */
        if (!(counter1 & ExplodeStar_VelMask[(stars[k].timer >> 4) & 3])) {   /* (slower as its timer runs down) */
            int p = stars[k].x * 16 + stars[k].xf + stars[k].xvel; stars[k].x = p >> 4; stars[k].xf = p & 15;
            p = stars[k].y * 16 + stars[k].yf + stars[k].yvel; stars[k].y = p >> 4; stars[k].yf = p & 15;
        }
        stars[k].timer--;
    }
}
static int ft_quads(void) { for (int k = 0; k < NSTAR; k++) if (stars[k].on) return NSTAR; return 0; }
static void ft_draw(float z) {                  /* (pattern $73, its palette cycling - Level_NoStopCnt / 4 + its slot) */
    if (!ft_quads()) return;
    for (int k = 0; k < NSTAR; k++) {
        if (!stars[k].on) { quad(0, 0, 0, 0, 0, 0, 0, 0, 0); continue; }
        ft_quadg(FTG_STAR, 0x73, ((counter1 >> 2) + k) & 3, stars[k].x, stars[k].y, 0, 0, z);
    }
}

static void boomboom_init(obj_t *o) {             /* ObjInit_BoomBoom */
    o->var4 = o->y >> 8;                          /* (his Y Hi in the level: which lock Map_DoFortressFX busts on the map) */
    o->y = (o->y & 0xFF) | 0x100;                 /* (always Y Hi 1) */
    o->hits = 37;                                 /* (Objects_HitCount: 5 fireballs - he goes down at $20) */
    o->frame = 7; o->pal = 3;
    o->target = o->x & ~0xFF;                     /* (his room: the screen SMB3 locks its scroll to) */
}
static void bb_ball(obj_t *o) {                   /* PRG003_AE95: Boom Boom becomes the (?) ball */
    o->flip = 0; o->id = OBJ_BOOMBOOMQBALL; o->pal = 1;
    BT.clock_stop = 1;                            /* (Level_TimerEn: the clock stops) */
    o->x += 8; o->xvel = 0; o->var5 = 0; o->frame = 0; o->timer = o->timer2 = 0;
    o->yvel = -0x38;                              /* (it bounces up a bit) */
    sfx_level1(SFX1_BABOOM);                      /* (SND_LEVELBABOOM) */
    stars_start(o->x + 4, o->y + 16);
    rt_log("smb3", "fortress: Boom Boom is beaten - the (?) ball at (%d, %d)", o->x, o->y);
}
static void bb_move(obj_t *o) {                   /* PRG003_AB8E: Object_Move (group 2), the floor, the ceiling, walls and his screen's edges */
    bro_move(o);
    if (o->det & 4) hit_ground(o);
    if (o->det & 8) o->yvel = 1;                  /* (off the ceiling; Object_BumpBlocks not done) */
    if (o->det & 3) { about_face(o); return; }
    int sx = (o->x - o->target) & 0xFF;           /* (Objects_SpriteX, his screen's scroll locked) */
    if (o->xvel < 0 ? sx < 8 : sx >= 224) about_face(o);
}
static void bb_anim_move(obj_t *o) {              /* PRG003_AB78: his arms flail (frames 0-5 every 4 Var3), then he moves */
    if (!(o->var3 & 3) && ++o->frame >= 6) o->frame = 0;
    bb_move(o);
}
static void bb_hit(obj_t *o) {                    /* BoomBoom_HitTest: Player_HitEnemy (giant: stompable from 8 above), his own answer */
    for (int n = 0; n < 8; n++) {
        if (!pp[n].on || wb_hidden(n) || pipe_hidden(n) || o->timer2) continue;
        if (!intersect(pl_box(n), obj_box(o))) continue;
        if (pp[n].star) {                         /* (Player_StarInv: killed - -$38, the kick sound, 100 points; next frame the ball) */
            o->state = OS_KILLED; o->yvel = -0x38; o->xvel = xdiff(o, n) ? -8 : 8; sfx_player(SFXP_KICK); score_pop(5, o->x + 8, o->y, n);
            rt_log("smb3", "fortress: player %d's star hits Boom Boom", n + 1);
            return;
        }
        int stomp = pp[n].y <= o->y - 8 && (pp[n].yvel >= 0 || kill_tally[n]);
        if (!stomp || o->frame == 7) {            /* (from the side or below, or onto his spiky shell: hurt) */
            if (!pp[n].noharm) pl_hurt(n);
            continue;
        }
        if (pp[n].yvel < 0) continue;
        sfx_player(SFXP_SQUISH);
        score_pop(o->var5 + 7, o->x + 8, o->y, n);   /* (1000, 2000, 4000) */
        pl_bounce_v(n, 3.0);                      /* (Player_YVel -$30) */
        int was = o->var5++;
        rt_log("smb3", "fortress: player %d stomps Boom Boom (state %d -> %d)", n + 1, was, o->var5);
        if (was == 4) { o->timer = 0x80; return; } /* (the third: he dies) */
        o->yvel = o->xvel = 0; o->var7 = o->var3 = 0;
        o->timer2 = 0x30;                         /* (squashed, then up again) */
        return;
    }
}
static void bb_getup(obj_t *o) {                  /* PRG003_AA92 with Var6: getting up */
    int i = o->var6 >> 3; o->var6--;
    o->frame = BoomBoom_GetupFrames[i & 15];
    if (o->var6 == 0x10) { o->yvel = -0x2D; o->xvel = BoomBoom_TowardsPlayerXVel[bb_toward(o)]; }   /* (a hop towards the Player) */
    if ((counter1 & 1) && o->xvel) o->xvel += o->xvel < 0 ? 1 : -1;
    bb_hit(o);
    if (o->state == OS_NORMAL) bb_move(o);
}
static void norm_boomboom(obj_t *o) {             /* ObjNorm_BoomBoom */
    if (o->hits == 0x20) { o->hits--; o->var5 = 5; o->timer = 0x50; rt_log("smb3", "fortress: Boom Boom's fifth fireball"); return; }
    if (o->var5 == 5) {                           /* BoomBoom_Death: frame 8, his colours cycling, then the ball */
        o->frame = 8;
        if (!o->timer) bb_ball(o);
        return;
    }
    if (o->timer2) {                              /* (squashed: wiggling, frames 8 / 9) */
        if (o->timer2 == 1) o->var6 = 0x2F;
        o->frame = (counter1 & 4) ? 9 : 8;
        return;
    }
    if (o->var6) { bb_getup(o); return; }
    bb_hit(o);
    if (o->state != OS_NORMAL) return;
    o->var3++;
    switch (o->var5) {
    case 0: {                                     /* BoomBoom_Init: crouched in his shell till the screen comes round to his room */
        o->frame = 7;
        if (cam_l_ > o->target + 7 || cam_r_ < o->target + 256 - 7) return;
        int n = near_pl(o);
        if (n < 0 || !pp[n].ground) return;
        nes_ram_ptr()[SMB3_Sound_QMusic2] = 0x50; /* (MUS2B_BOSS) */
        o->var5 = 2; o->var6 = 0x2F;
        rt_log("smb3", "fortress: Boom Boom wakes (his room %d-%d, the screen %.0f-%.0f)", o->target, o->target + 256, cam_l_, cam_r_);
        return; }
    case 1: o->var5++; return;                    /* BoomBoom_Unused */
    case 2:                                       /* BoomBoom_PrimaryAttack: running about, his arms flailing */
        o->var1 = (o->var1 + 1) & 0xFF;
        if (!o->var1) { o->var6 = 0x3F; o->xvel = bb_toward(o) ? -0x20 : 0x20; bb_getup(o); return; }   /* (back into his shell a moment, sliding) */
        if (!(o->var1 & 0x3F)) o->xvel = BoomBoom_TowardsPlayerXVel[bb_toward(o)];
        bb_anim_move(o);
        return;
    case 3:                                       /* BoomBoom_SeconaryAttack (the jumping one) */
        if (o->var7) {                            /* (tensed for a jump: slowing, frame $0B) */
            if (!(counter1 & 3) && o->xvel) o->xvel += o->xvel < 0 ? 1 : -1;
            o->frame = 0x0B;
            if (!--o->var7) { o->yvel = -0x60; o->xvel = BoomBoom_TowardsPlayerXVel[bb_toward(o)]; }
            return;
        }
        if (!(o->det & 4)) apply_xvel(o);         /* (twice as fast through the air) */
        bb_anim_move(o);
        if (!(o->det & 4)) return;
        if (!(counter1 & 0x3F)) { o->xvel = BoomBoom_TowardsPlayerXVel[bb_toward(o)]; return; }
        if (!(((counter1 + 0x1F) << 1) & 0xFF)) o->var7 = bb_world1() ? 0x30 : 0x18;   /* (ticks tensed till the jump) */
        return;
    case 4:                                       /* BoomBoom_FinalAttack: faster */
        o->var3++;
        bb_anim_move(o);
        if (!(o->det & 4) || (counter1 & 0x1F)) return;
        o->xvel = BoomBoom_FinalAttackXVel[bb_toward(o) + (bb_world1() ? 2 : 0)];
        return;
    }
}
static void boomboom_killed(obj_t *o) {           /* (ObjNorm_BoomBoom out of the Normal state - a star, a shell: the ball at $70 of his screen) */
    o->state = OS_NORMAL;
    o->y = 0x170; o->x = (o->x & ~0xFF) | 0x70;
    bb_ball(o);
}
static void boomboom_draw(const obj_t *o, int x, float z) {   /* BoomBoom_Draw: Object_DrawTallAndHFlip 8 in (6 quads) */
    int f = o->frame % 22, hf = (o->flip & SPR_HFLIP) != 0;
    int pal = o->var5 == 5 && o->timer ? o->timer & 3 : 3;              /* (dying: Objects_ColorCycle) */
    const uint8_t *p = ObjP4B + f * 4;
    int bx = x + 8, by = o->y + (o->var7 ? 2 : 0);                      /* (tensed for a jump: 2 down) */
    for (int r = 0; r < 2; r++) {                                       /* (the left half as it is, the right turned; a pair's order swaps with his facing) */
        uint8_t a = hf ? p[r * 2 + 1] : p[r * 2], b = hf ? p[r * 2] : p[r * 2 + 1];
        ft_quadg(FTG_BOOM, a, pal, bx, by + r * 16, 0, 0, z); ft_quadg(FTG_BOOM, b, pal, bx + 8, by + r * 16, 1, 0, z);
    }
    ft_quadg(FTG_BOOM, BoomBoom_PatternLeft[f], pal, x, o->y + BoomBoom_SprYOffArmLeft[f], 0, 0, z);   /* (his arms) */
    ft_quadg(FTG_BOOM, BoomBoom_PatternRight[f], pal, x + 24, o->y + BoomBoom_SprYOffArmRight[f], 1, 0, z);
}

static int norm_qball(obj_t *o) {                 /* ObjNorm_BoomBoomQBall - 1: the level's over (stop here) */
    if (o->timer) {                               /* (the bonus counted: a moment, then out to the map) */
        if (o->timer != 1 || o->var7) return 0;
        o->var7 = 1;
        nes_ram_ptr()[SMB3_Map_DoFortressFX] = (uint8_t)o->var4;   /* (the lock it busts on the map) */
        for (int i = 0; i < 8; i++) kept_rest[i] = (int)R32(MOD_PY_REST + 4 * (uint32_t)i);   /* (no life lost) */
        keep_rest = 1;
        if (map_level_end(blk_ctx, blk_base, 0)) { rt_log("smb3", "fortress: cleared - SMB3's map (Map_DoFortressFX %d)", o->var4); return 1; }
        rt_log("smb3", "fortress: cleared - 1-1 again (no SMB3 map)");
        keep_counters = 1; smb3_stage_begin(blk_ctx, blk_base); keep_counters = 0;
        return 1;
    }
    if (o->var5) {                                /* (taken: the time left into the score) */
        if (!do_time_bonus()) o->timer = 0x40;
        return 0;
    }
    if (o->yvel >= 0)
        for (int n = 0; n < 8; n++) if (pp[n].on && !wb_hidden(n) && !pipe_hidden(n) && intersect(pl_box(n), obj_box(o))) {
            o->var5 = 1;
            mus_q1(0x04);                         /* (MUS1_BOSSVICTORY) */
            rt_log("smb3", "fortress: player %d takes the (?) ball", n + 1);
            return 0;
        }
    obj_move2(o);                                 /* Object_DoMoveBounceConveyor */
    if ((o->det & 4) && (o->y & 0xFF) >= 0x70) {  /* (only the floor at $70 and below on its screen) */
        int yv = o->yvel; hit_ground(o);
        int b = -((yv & 0xFF) >> 2);              /* (a bounce at a quarter) */
        if (b != -1 && b != -2) o->yvel = b;
    }
    return 0;
}
static void qball_draw(const obj_t *o, int x, float z) {   /* Object_ShakeAndDraw (2 quads; none once taken) */
    if (o->var5) { quad(0, 0, 0, 0, 0, 0, 0, 0, 0); quad(0, 0, 0, 0, 0, 0, 0, 0, 0); return; }
    ft_quadg(FTG_QBALL, 0xBD, 1, x, o->y, 0, 0, z); ft_quadg(FTG_QBALL, 0xBF, 1, x + 8, o->y, 0, 0, z);
}
