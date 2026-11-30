/* smb3_stage_cannon.inc - SMB3's "cannon fire" objects (included by smb3_stage_enemies.inc).
 *
 * In SMB3's object lists the IDs from $BC up (OBJ_CFIRE_*: $BB + the cannon fire's ID) aren't
 * objects: as one spawns by scroll it takes a cannon fire slot (prg005 CannonFire_Init: eight
 * slots, the new one in slot 0, the others moved along - the last one's creator marked unspawned
 * again; its X, Y from the list, Var and Timer2 0, Timer $60 - a 4-way cannon's 0). Each frame
 * (prg007 CannonFire_UpdateAndDraw - not while the game's halted or the goal card is taken) each
 * slot, 7 down to 0, counts its Timer and Timer2 down and does its kind's work. They stay till
 * the slot is wanted again.
 * Done so far: the Goomba pipe (CFIRE_GOOMBAPIPE_L / _R, 5 / 6 - World 1's 1-2, issue #37):
 * CFire_GoombaPipe - each time its Timer runs out, Timer $70 and Var + 1; on three counts of four
 * a Goomba (PrepareNewObjectOrAbort: object slots 4 down to 0, none free - none) at the pipe's X
 * and 3 above its Y, only if the Player is on the pipe's output side (Level_ObjCalcXDiffs: the
 * right one for _R, the left for _L - else none); turned that way (Goomba_InitFlipBits), PAL3,
 * Var1 $28: ObjNorm_GroundTroop walks it out - X velocity only, no gravity, no walls - for $28
 * frames. The other cannon fires (Bullet Bills, cannons, Rocky Wrenches, lasers - Worlds 2+)
 * take their slots and do nothing yet. */

#define OBJ_CFIRE_FIRST 0xBC
#define NCF 8
enum { CFIRE_4WAY = 4, CFIRE_GOOMBAPIPE_L = 5, CFIRE_GOOMBAPIPE_R = 6 };
static struct { int id, x, y, timer, timer2, var, parent; } cf[NCF];
static int obj_cfire(int id) { return id >= OBJ_CFIRE_FIRST && id <= OBJ_CFIRE_FIRST + 0x14; }   /* (cannon fires 1-$15) */
static void cf_reset(void) { memset(cf, 0, sizeof cf); }
static void cf_init(int k) {                      /* CannonFire_Init */
    if (cf[NCF - 1].id && cf[NCF - 1].parent >= 0 && cf[NCF - 1].parent < OL.n) OL.spawned[cf[NCF - 1].parent] = 0;   /* (its creator can spawn it again) */
    memmove(&cf[1], &cf[0], sizeof cf[0] * (NCF - 1));
    cf[0].id = OL.id[k] - (OBJ_CFIRE_FIRST - 1);
    cf[0].x = OL.col[k] * 16; cf[0].y = OL.row[k] * 16;
    cf[0].var = 0; cf[0].timer2 = 0; cf[0].timer = cf[0].id == CFIRE_4WAY ? 0 : 0x60;
    cf[0].parent = k; OL.spawned[k] = 1;
    rt_log("smb3", "cannon fire: %02X (kind %d) at (%d, %d)%s", OL.id[k], cf[0].id, cf[0].x, cf[0].y,
           cf[0].id == CFIRE_GOOMBAPIPE_L || cf[0].id == CFIRE_GOOMBAPIPE_R ? "" : " - not ported: it does nothing");
}
static void cf_goombapipe(int i) {                /* CFire_GoombaPipe */
    if (cf[i].timer) return;
    cf[i].timer = 0x70;
    if (!(++cf[i].var & 3)) return;
    int s = NOBJ - 1; while (s >= 0 && ob[s].state != OS_DEAD) s--;     /* (PrepareNewObjectOrAbort: 4 down to 0) */
    if (s < 0) return;
    obj_t t; memset(&t, 0, sizeof t); t.x = cf[i].x;
    int out = cf[i].id == CFIRE_GOOMBAPIPE_L ? 1 : 0;                   /* (0: out to the right) */
    if (xdiff(&t, near_pl(&t)) != out) return;                         /* (the Player on the other side: none) */
    obj_t *o = &ob[s]; memset(o, 0, sizeof *o);
    o->state = OS_NORMAL; o->id = OBJ_GOOMBA; o->spawn = -1; o->holder = -1;
    o->x = cf[i].x; o->y = cf[i].y - 3;
    o->flip = out ? 0 : SPR_HFLIP;                                      /* (Goomba_InitFlipBits) */
    o->pal = 3; o->var1 = 0x28;                                         /* (walking out of the pipe) */
    rt_log("smb3", "cannon fire: a Goomba out of the pipe at (%d, %d), going %s", o->x, o->y, out ? "left" : "right");
}
static void cf_frame(void) {                      /* CannonFire_UpdateAndDraw (each frame, before the objects) */
    if (goal.phase) return;                       /* (EndCard_Flag) */
    for (int i = NCF - 1; i >= 0; i--) {
        if (!cf[i].id) continue;
        if (cf[i].timer) cf[i].timer--;
        if (cf[i].timer2) cf[i].timer2--;
        if (cf[i].id == CFIRE_GOOMBAPIPE_L || cf[i].id == CFIRE_GOOMBAPIPE_R) cf_goombapipe(i);
    }
}
