/* smb3_stage_autoscroll.inc - SMB3's auto scroll in the stage (included by smb3_stage_enemies.inc).
 *
 * OBJ_AUTOSCROLL ($D3) in a level's object list turns it on as it spawns
 * (ObjAutoScroller_Init, prg005). Its column byte is the configuration, not a place:
 *  - $60: the water line, not a scroll;
 *  - else high nibble Level_AScrlSelect (the kind), low nibble Level_AScrlLimitSel (which
 *    level's script; +$10 for kind 1).
 * Kinds 0 and 1 - 1-4 and 3-6, the Airships, the Coin Ship, Coin Heaven, 5-6, 6-2, 6-7, 7-4,
 * World 8's Battleship and Tanks - are AutoScroll_Horizontal (prg009), ported here with its
 * tables read from the ROM (bank 9 at $A000; AScroll_HorizontalInitMove in bank 0 at $C000):
 *  - a script of movement commands (AScroll_Movement: bits 2-3 accelerate the horizontal speed,
 *    0-1 the vertical, by AScroll_VelAccel 0 / +1 / -1 / -1; bits 4-7 a movement loop);
 *  - each held AScroll_MovementRepeat ticks of 4 frames (Level_AScrlTimer);
 *  - movement loops (AScroll_MovementLoop / _Ticks: an Airship's bobbing at its end);
 *  - the speeds 4.4 fixed point into Level_AScrlPosH (16 bits) and Level_AScrlPosV.
 * The stage's camera then shows SMB3's 256-wide screen at Level_AScrlPosH, centred in NSMBW's
 * wider one and kept inside the level (smb3_stage_camera), and Vert_Scroll = Level_AScrlPosV.
 * The players are NSMBW's: its own screen edges push and stop them (AScroll_MovePlayer is SMB3's
 * Player's). Kind 3, the spike ceilings (World 1's and 2's towers: AutoScroll_SpikeCeiling), is
 * below. The other kinds - 2 the up-right diagonal (5-9), 4 the Boo room, 5 the floating levels -
 * aren't ported yet: logged, no scroll.
 *
 * Kind 3: SMB3 scrolls the screen above a 32-pixel partition (UPDATERASTER_32PIXPART: the floor -
 * the level's rows from $190, 25 and 26 - stays put) to Level_AScrlPosV, so the ceiling, and
 * everything above the floor, comes down on screen and goes back up. Level_AScrlVar the way: 0 down
 * (Level_AScrlVVel to -8, 1 every 8 ticks), 1 up (to +8); at AScroll_SpikeCeilVLimits ($7C / $EF;
 * script 1: $CF / $EF) it stops, turns, SND_LEVELBABOOM as it lands, and shakes $20 frames
 * (Level_AScrlTimer: Level_AScrlPosV's bit 0 flipped on its odd counts). The camera doesn't move:
 * here the rows above the floor line are drawn and collided that much lower (`as_spike_shift`:
 * $EF - Level_AScrlPosV), cut off at the line, as SMB3's split shows them. Spike tiles hurt
 * (`spikes_frame`, smb3_stage_enemies.inc - SMB3's Level_Tile_Head / GndL / GndR rule, any level). */

#define AS_ROM9(a)   smb3_rom[16 + 9 * 0x2000 + ((a) - 0xA000)]
#define AS_ROM0(a)   smb3_rom[16 + 0 * 0x2000 + ((a) - 0xC000)]
#define AS_MOVEMENT       0xB949                 /* AScroll_Movement */
#define AS_REPEAT         0xBA37                 /* AScroll_MovementRepeat */
#define AS_VELACCEL       0xBB25                 /* AScroll_VelAccel */
#define AS_LOOPSTART      0xBB29                 /* AScroll_MovementLoopStart (by Level_AScrlLoopSel - 2) */
#define AS_LOOP           0xBB32                 /* AScroll_MovementLoop */
#define AS_LOOPTICKS      0xBB60                 /* AScroll_MovementLoopTicks */
#define AS_ENDLOOPSEL     0xB934                 /* AScroll_MoveEndLoopSelect */
#define AS_INITMOVE       0xDEBC                 /* AScroll_HorizontalInitMove (bank 0) */
#define OBJ_AUTOSCROLL    0xD3

static struct {
    int on;                                      /* Level_HAutoScroll */
    int sel, lim, var, loopsel, rep, cur, ticks, timer;   /* Level_AScrlSelect, _LimitSel, _Var, _LoopSel, _MoveRepeat, _LoopCurMove, _MoveTicks, _Timer */
    int8_t hv, vv; uint8_t hf, vf;               /* Level_AScrlHVel / VVel, their fractions */
    int posh, posv;                              /* Level_AScrlPosH (with PosHHi), Level_AScrlPosV */
    int carry;                                   /* Level_AScrlHVelCarry: this frame's whole pixels */
    uint8_t on_tank[8];                          /* World8Tank_OnTank, each player's */
    int logged;
} AS;
static void as_reset(void) { memset(&AS, 0, sizeof AS); }

/* ObjAutoScroller_Init (vtop: the level's view top now - SMB3's Vert_Scroll) */
static void as_init(int col, float vtop) {
    if (col == 0x60) return;                     /* (UPDATERASTER_WATERLINE: no scroll) */
    int was = AS.on && AS.sel == 3 ? AS.posv : -1;   /* (a second one in a spike room: Level_AScrlPosV = Vert_Scroll - where the ceiling is now) */
    as_reset();
    int y = col & 0x0F; AS.sel = col >> 4;
    if (AS.sel < 3) { if (AS.sel == 1) y |= 0x10; AS.var = AS_ROM0(AS_INITMOVE + y); }
    /* Level_AScrlPosV = Vert_Scroll: SMB3's own, as it brought the level up (the stage's view is
       still settling on the players then); else the stage's */
    int vs = nes_ram_ptr()[SMB3_Vert_Scroll];
    AS.lim = y; AS.posv = vs ? vs : (int)(vtop + 0.5f); AS.on = 1;
    if (was >= 0 && AS.sel == 3) AS.posv = was;
    rt_log("smb3", "autoscroll: kind %d, script %02X, Vert_Scroll %d (view %.0f)%s", AS.sel, AS.lim, vs, vtop, AS.sel == 2 || AS.sel > 3 ? " - this kind isn't ported yet: no scroll" : AS.sel == 3 ? " - the spike ceiling" : "");
}
/* AutoScroll_ApplyHVel / _ApplyVVel: the 4.4 speed into the position */
static int as_apply(int8_t v, uint8_t *frac, int *pos) {
    int t = ((uint8_t)(v << 4)) + *frac; *frac = (uint8_t)t;
    int d = (v >> 4) + (t >> 8);                 /* (the whole part, signed, and the fraction's carry) */
    *pos += d; return d;
}
/* AScroll_MovePlayer's World 8 Tank part (Level_AScrlLimitSel $13+): a player who last stood up on
   a tank (not on the ground below: Player_Y $170+) rides along with the scroll - the tank rolling
   under them. (Pushing at the screen's edges is NSMBW's own, for its players) */
static void as_tank_players(void) {
    if (AS.lim < 0x13) return;
    for (int n = 0; n < 8; n++) {
        if (!pp[n].on || !pp[n].pl) continue;
        if (pp[n].ground) AS.on_tank[n] = pp[n].y < 0x170;
        if (AS.on_tank[n] && AS.carry) { uint32_t pl = pp[n].pl; W32(pl + PL_POS, fbits(RF(pl + PL_POS) + (float)AS.carry)); }
    }
}
/* AutoScroll_Horizontal, its command script (PRG009_BBCC on) */
static void as_horizontal(void) {
    AS.carry = as_apply(AS.hv, &AS.hf, &AS.posh);
    as_tank_players();
    if (AS.timer & 1) return;                    /* (every other tick: the vertical, the script) */
    as_apply(AS.vv, &AS.vf, &AS.posv);
    if (AS.timer >> 1) return;
    int a, y;
    if (AS.ticks) goto bc66;
    if (AS.rep) goto bc3a;
bbe9:
    if (AS.var == AS_ROM0(AS_INITMOVE + AS.lim + 1)) {                   /* (the last command: the end) */
        AS.hv = 0;
        a = AS_ROM9(AS_ENDLOOPSEL + AS.lim);
        if (a) { AS.loopsel = a; AS.rep = 0xFF; goto bc31; }             /* (an Airship: bobbing on for ever) */
        AS.vv = 0; AS.hf = 0;
        if (!AS.logged) { AS.logged = 1; rt_log("smb3", "autoscroll: the end, at %d", AS.posh); }
        return;
    }
    AS.var = (AS.var + 1) & 0xFF; y = AS.var;                             /* PRG009_BC16 (8 bits: a script starts at its offset - 1, $FF for the first) */
    a = AS_ROM9(AS_MOVEMENT + AS.var) >> 4;
    if (!a) goto bc60;
    AS.loopsel = a; AS.rep = AS_ROM9(AS_REPEAT + AS.var);
bc31:
    AS.cur = AS_ROM9(AS_LOOPSTART + AS.loopsel - 2);
bc3a:
    if (AS.cur == AS_ROM9(AS_LOOPSTART + AS.loopsel - 1)) {               /* (the loop's end: again from its start) */
        AS.cur = AS_ROM9(AS_LOOPSTART + AS.loopsel - 2);
        if (!(AS.rep & 0x80)) { AS.rep--; if (!AS.rep) goto bbe9; }
    }
    AS.cur = (AS.cur + 1) & 0xFF; y = AS.cur;                             /* PRG009_BC55 */
    a = AS_ROM9(AS_LOOPTICKS + AS.cur - 1);
    if (a) goto bc63;
bc60:
    a = AS_ROM9(AS_REPEAT + y);
bc63:
    AS.ticks = a;
bc66:
    AS.ticks = (AS.ticks - 1) & 0xFF;
    if (AS.rep && !((a = AS_ROM9(AS_LOOP + AS.cur - 1)) & 0x80)) { }      /* (a loop's command) */
    else a = AS_ROM9(AS_MOVEMENT + AS.var);
    AS.hv = (int8_t)(AS.hv + (int8_t)AS_ROM9(AS_VELACCEL + ((a >> 2) & 3)));   /* PRG009_BC7C */
    AS.vv = (int8_t)(AS.vv + (int8_t)AS_ROM9(AS_VELACCEL + (a & 3)));
    AS.timer = 4;
}
/* AutoScroll_SpikeCeiling (kind 3): AS.var the way (Level_AScrlVar), AS.timer the stop's shake */
static int as_spike_shift(void) { return AS.on && AS.sel == 3 && AS.posv < 0xEF ? 0xEF - AS.posv : 0; }
static void as_spike(void) {
    static const int8_t vlim[2] = {-8, 8}, acc[2] = {-1, 1};                 /* (AScroll_SpikeCeilVVelLimit, ASFloat_VelAccel) */
    static const uint8_t lims[2][2] = {{0x7C, 0xEF}, {0xCF, 0xEF}};          /* (AScroll_SpikeCeilVLimits) */
    if (!AS.timer) {
        as_apply(AS.vv, &AS.vf, &AS.posv);
        if (!(counter1 & 7) && AS.vv != vlim[AS.var & 1]) AS.vv += acc[AS.var & 1];
        if (AS.posv != lims[AS.lim & 1][AS.var & 1]) return;
        AS.vv = 0; AS.var ^= 1;
        if (AS.var) sfx_level1(SFX1_BABOOM);                                 /* (down: the "Wham") */
        AS.timer = 0x20;
        if (getenv("SMB3_AUTOSCROLL_LOG")) rt_log("smb3", "autoscroll: the spike ceiling at its %s (%d)", AS.var ? "lowest" : "highest", AS.posv);
    }
    AS.posv ^= AS.timer & 1;                                                 /* (the shake) */
}
/* AutoScroll_Do, each frame the objects run (they stop when the game does: Player_HaltGame) */
static void as_frame(void) {
    if (!AS.on || AS.sel == 2 || AS.sel > 3) return;
    if (AS.timer) AS.timer--;
    if (AS.sel == 3) { as_spike(); return; }
    as_horizontal();
    if (getenv("SMB3_AUTOSCROLL_LOG") && !(counter1 & 15)) rt_log("smb3", "autoscroll: x %d y %d (speed %d, %d; command %d, ticks %d, loop %d / %d)", AS.posh, AS.posv, AS.hv, AS.vv, AS.var, AS.ticks, AS.loopsel, AS.rep);
}
static int as_scrolling(void) { return AS.on && AS.sel <= 1; }
