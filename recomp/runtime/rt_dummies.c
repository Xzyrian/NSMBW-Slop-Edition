/* rt_dummies.c - artificial players ("dummies") for testing multiplayer (docs/DUMMIES.md).
 *
 * An outside tool (tools/dummies/nsmbw_dummies.c: a small window app on Windows, a command line
 * on Linux) asks the running game for N dummies over a localhost-only UDP port (settings.ini
 * `dummy_port`, default 41795; RT_DUMMY_PORT for tests). The game puts each dummy in a free
 * player slot (rt_remotes.c slot kind A_DUMMY: an emulated controller like the keyboard's) and
 * presses its buttons itself every frame:
 *  - idle    nothing (it only fills the slot);
 *  - mirror  player 1's buttons, 10 frames later per dummy (a conga line);
 *  - follow  runs after player 1: toward it, jumping at walls, gaps, when stuck or when player 1
 *            is above it;
 *  - bot     plays on its own: runs right, jumps walls / gaps / when stuck, now and then for
 *            enemies; backs off and tries again when stuck for long.
 * follow and bot look at the level from inside the game (each player's dAcPy_c::executeMain:
 * rt_retro.c), where its collision can be asked (the module's unit-at-tile lookup, SMB3 / SMW
 * stages included), so the tool only says how many and which mode.
 * Menus: in Who's playing? a dummy's row is ready as a guest (rt_menu.c); at the character
 * select it presses 2 (join, then choose) until its card has decided, stepping right when its
 * character is taken. Each dummy prefers a character nobody else has (the 8 bodies' models);
 * past the 8 bodies (more than 8 players - not possible yet) the duplicates would get a hue
 * shift: phase 2, with the player limit.
 *
 * Protocol (UDP text, one line per packet, 127.0.0.1 only):
 *   tool -> game  "NSMBWDUMMIES 1 SET <count> <mode>"  (count 0-7, mode idle|mirror|follow|bot) -
 *                 sent every 0.5 s while connected (it is the keep-alive)
 *                 "NSMBWDUMMIES 1 BYE"                 (all dummies out)
 *   game -> tool  "OK <count got> <slot>,<slot>,..."   or "ERR <text>"
 * Nothing from the tool for 3 s: its dummies leave. Not in an online game (its players are the
 * session's). Log lines [dummies]. */
#include "rt.h"
#include "mod_grow.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET dsock_t;
#define DBAD INVALID_SOCKET
#define dclose closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
typedef int dsock_t;
#define DBAD (-1)
#define dclose close
#endif

extern uint64_t g_frames_presented;
int remotes_dummy_take(int *slot);              /* (rt_remotes.c) */
void remotes_dummy_release(int s);
int remotes_player_of_slot(int s);
int chars_count(void);
const char *chars_id(int c);
int chars_index(const char *id);
void chars_set_slot_profile(int s, const char *tag, int pref);
int gs_char_select_ready(void);                 /* (rt_gamesetup.c) */
int gs_player_decided(int n);                   /* (rt_gamesetup.c: 1 decided, 0 not, -1 no card) */

enum { DM_IDLE, DM_MIRROR, DM_FOLLOW, DM_BOT, DM_MODES };
static const char *MODE_NAME[DM_MODES] = {"idle", "mirror", "follow", "bot"};
#define MAXD 7
#define NSLOT 8
/* the remote held sideways (report order): the d-pad's down is right on the screen */
enum { K_RIGHT = 0x0004, K_LEFT = 0x0008, K_UP = 0x0002, K_DOWN = 0x0001, K_2 = 0x0100, K_1 = 0x0200 };

typedef struct {
    int on, slot, mode, idx;
    uint32_t out; uint64_t out_frame;           /* (in a level: what executeMain decided) */
    float lastx; int stuck, jump_t, cool, back_t; uint32_t rng;
    uint64_t cs_since;
} dummy_t;
static dummy_t D[MAXD];
static int want_n, want_mode;
static dsock_t dsk = DBAD;
static struct sockaddr_in tool_addr; static int have_tool;
static uint64_t tool_heard;
static uint32_t p1_hist[256]; static uint64_t p1_frame;   /* player 1's buttons by frame (mirror) */
static struct { float x, y; uint64_t frame; } plpos[8];   /* each player's place as it last ran */

static uint64_t dms(void) { return rt_now_ns() / 1000000ull; }
static float RF(uint32_t a) { uint32_t u = R32(a); float f; memcpy(&f, &u, 4); return f; }

/* ---- slots ---- */
static dummy_t *of_slot(int s) { for (int i = 0; i < MAXD; i++) if (D[i].on && D[i].slot == s) return &D[i]; return NULL; }
int dummies_is(int s) { return of_slot(s) != NULL; }
static void pick_pref(dummy_t *d) {
    /* a character with a body (model) of its own nobody else prefers: Luigi, the Toads, ... */
    static const char *order[] = {"luigi", "ala_gold", "buckenberry", "toadette", "toadsworth", "daisy", "rosalina", "mario"};
    int k = d->idx % 8, c = chars_index(order[k]);
    char tag[5]; snprintf(tag, sizeof tag, "BOT%d", d->idx + 1);
    chars_set_slot_profile(d->slot, tag, c < chars_count() ? c : -1);
}
static void set_count(int n, int mode) {
    if (n < 0) n = 0;
    if (n > MAXD) n = MAXD;
    for (int i = n; i < MAXD; i++) if (D[i].on) { remotes_dummy_release(D[i].slot); rt_log("dummies", "dummy %d out (player slot %d)", i + 1, D[i].slot + 1); D[i].on = 0; }
    for (int i = 0; i < n; i++) {
        if (!D[i].on) {
            int s;
            if (!remotes_dummy_take(&s)) { if (i == 0 || D[i - 1].on) rt_log("dummies", "no free player slot for dummy %d", i + 1); break; }
            memset(&D[i], 0, sizeof D[i]);
            D[i].on = 1; D[i].slot = s; D[i].idx = i; D[i].mode = mode; D[i].rng = 0x9E3779B9u * (uint32_t)(i + 1);
            pick_pref(&D[i]);
            rt_log("dummies", "dummy %d in player slot %d (%s)", i + 1, s + 1, MODE_NAME[mode]);
        }
        if (D[i].mode != mode) { D[i].mode = mode; rt_log("dummies", "dummy %d: %s", i + 1, MODE_NAME[mode]); }
    }
    want_n = n; want_mode = mode;
}

/* ---- the tool's port ---- */
static void reply(const char *s) { if (dsk != DBAD && have_tool) sendto(dsk, s, (int)strlen(s), 0, (const struct sockaddr *)&tool_addr, sizeof tool_addr); }
static void open_port(void) {
    static int tried; if (tried) return; tried = 1;
    int port = 41795;
    {   char p[1200]; snprintf(p, sizeof p, "%s/settings.ini", g_root); FILE *f = fopen(p, "r");
        if (f) { char line[160]; while (fgets(line, sizeof line, f)) sscanf(line, " dummy_port = %d", &port); fclose(f); } }
    if (getenv("RT_DUMMY_PORT")) port = atoi(getenv("RT_DUMMY_PORT"));
    if (port <= 0) { rt_log("dummies", "off (dummy_port = 0)"); return; }
#ifdef _WIN32
    { WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); }
#endif
    dsk = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (dsk == DBAD) return;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons((uint16_t)port);   /* (this PC only) */
    if (bind(dsk, (struct sockaddr *)&a, sizeof a)) { dclose(dsk); dsk = DBAD; rt_log("dummies", "port %d is in use - no dummies", port); return; }
#ifdef _WIN32
    { u_long nb = 1; ioctlsocket(dsk, FIONBIO, &nb); DWORD no = FALSE, br; WSAIoctl(dsk, 0x9800000C, &no, sizeof no, NULL, 0, &br, NULL, NULL); }
#else
    fcntl(dsk, F_SETFL, fcntl(dsk, F_GETFL) | O_NONBLOCK);
#endif
    rt_log("dummies", "listening for the dummies tool on 127.0.0.1:%d", port);
}
/* every update (rt_remotes.c) */
void dummies_poll(void) {
#ifndef _WIN32
    { void rt_watch_rearm(void); rt_watch_rearm(); }               /* (RT_WATCH, tests: rt_plat_linux.c) */
#endif
    static int trace_extra = -1; if (trace_extra < 0) trace_extra = getenv("RT_TRACE_EXTRA") != NULL;   /* (looked up once: every poll point) */
    if (trace_extra) {                                                /* (players 9+: the character table, when it changes) */
        static uint32_t last[33]; uint32_t cur[33]; for (int i = 0; i < 33; i++) cur[i] = R32(GROW_daPyMng_mPlayerType + 4 * (uint32_t)i);
        if (memcmp(cur, last, sizeof cur)) { char b[260]; int k = 0; for (int i = 0; i < 33; i++) k += snprintf(b + k, sizeof b - k, " %u", cur[i]); rt_log("players", "types now (frame %llu):%s", (unsigned long long)g_frames_presented, b); memcpy(last, cur, sizeof cur); }
    }
    /* (called at every poll point - tens of thousands of times a second: the socket is read at
       most every 2 ms, a system call each time otherwise; the tool sends every 0.5 s) */
    static uint64_t last_ns; uint64_t now_ns = rt_now_ns();
    if (now_ns - last_ns < 2000000ull) return;
    last_ns = now_ns;
    open_port();
    if (dsk == DBAD) return;
    for (int k = 0; k < 32; k++) {
        char b[256]; struct sockaddr_in from; socklen_t fl = sizeof from;
        int n = (int)recvfrom(dsk, b, sizeof b - 1, 0, (struct sockaddr *)&from, &fl);
        if (n <= 0) break;
        b[n] = 0;
        {   static int seen; if (seen++ < 5) rt_log("dummies", "packet from %s:%u: %.40s", inet_ntoa(from.sin_addr), ntohs(from.sin_port), b); }   /* (the first few: diagnosis) */
        if (ntohl(from.sin_addr.s_addr) >> 24 != 127) continue;          /* (only this PC) */
        char cmd[16] = "", ms[16] = ""; int ver = 0, cnt = 0;
        if (sscanf(b, "NSMBWDUMMIES %d %15s %d %15s", &ver, cmd, &cnt, ms) < 2 || ver != 1) { continue; }
        if (!have_tool || tool_addr.sin_port != from.sin_port) rt_log("dummies", "the dummies tool connected (port %u)", ntohs(from.sin_port));
        tool_addr = from; have_tool = 1; tool_heard = dms();
        if (!strcmp(cmd, "BYE")) { set_count(0, DM_IDLE); rt_log("dummies", "the dummies tool left"); reply("OK 0"); have_tool = 0; continue; }
        if (strcmp(cmd, "SET")) { reply("ERR unknown command"); continue; }
        if (session_on()) { reply("ERR not in an online game"); continue; }
        int mode = DM_IDLE; for (int m = 0; m < DM_MODES; m++) if (!strcmp(ms, MODE_NAME[m])) mode = m;
        set_count(cnt, mode);
        char r[96]; int got = 0, k2 = 0; for (int i = 0; i < MAXD; i++) if (D[i].on) got++;
        k2 = snprintf(r, sizeof r, "OK %d ", got);
        for (int i = 0; i < MAXD && k2 < (int)sizeof r - 4; i++) if (D[i].on) k2 += snprintf(r + k2, sizeof r - k2, "%s%d", k2 > 5 && r[k2 - 1] != ' ' ? "," : "", D[i].slot + 1);
        reply(r);
    }
    if (have_tool && dms() - tool_heard > 3000) { rt_log("dummies", "the dummies tool stopped answering - its dummies leave"); set_count(0, DM_IDLE); have_tool = 0; }
}

/* ---- player 1's buttons, for mirror (rt_remotes.c, each frame) ---- */
void dummies_note_p1(uint32_t b) { if (p1_frame != g_frames_presented) { p1_frame = g_frames_presented; } p1_hist[g_frames_presented & 255] = b; }

/* ---- the buttons a dummy's slot gives the game (rt_remotes.c) ---- */
uint32_t dummies_buttons(int s) {
    dummy_t *d = of_slot(s);
    if (!d) return 0;
    uint64_t f = g_frames_presented;
    int n = remotes_player_of_slot(s);
    /* the character select: 2 now and then (join, then choose) until its card has decided;
       every third try a step right first (its character taken) */
    if (gs_char_select_ready() && n >= 0) {
        if (gs_player_decided(n) == 1) return 0;
        if (!d->cs_since) d->cs_since = f;
        uint64_t wait = 30 + 20 * (uint64_t)d->idx;                  /* (one after another) */
        if (f - d->cs_since < wait) return 0;
        uint64_t u = f - d->cs_since - wait, k = u / 45, t = u % 45;   /* (a try every 45 frames) */
        if (t < 4) return K_2;                                          /* (2: join, then choose) */
        if (k >= 1 && k % 2 == 1 && t >= 20 && t < 24) return K_RIGHT; /* (two tries without deciding: that one's taken - the next) */
        return 0;
    }
    d->cs_since = 0;
    if (d->mode == DM_MIRROR) {                                         /* (player 1's, later) */
        uint64_t lag = 10 * (uint64_t)(d->idx + 1);
        return f > lag ? p1_hist[(f - lag) & 255] : 0;
    }
    if (d->mode == DM_FOLLOW || d->mode == DM_BOT) return f - d->out_frame <= 3 ? d->out : 0;   /* (in a level: executeMain's) */
    return 0;
}

/* ---- in a level: each player's dAcPy_c::executeMain (rt_retro.c) ---- */
#define PL_POS       0x0AC
#define PL_PLR_NO    0x38D
#define PL_BG_CROSS1 0x10D4
#define BGC_FOOT 1
#define A_UNIT_AT 0x80070C40u                   /* (the module's unit at tile x, y, layer: its high word - 1 solid, 0x20 a one-way top) */
static uint32_t unit(ppc_context *ctx, uint8_t *base, float wx, float wy) {
    return rt_gcall(ctx, base, A_UNIT_AT, 3, (uint32_t)(int)wx & 0xFFFF, (uint32_t)(int)(-wy) & 0xFFFF, 0u);
}
static int solid(ppc_context *ctx, uint8_t *base, float wx, float wy) { return (unit(ctx, base, wx, wy) & 1) != 0; }
static int standable(ppc_context *ctx, uint8_t *base, float wx, float wy) { return unit(ctx, base, wx, wy) != 0; }
void dummies_player_exec(ppc_context *ctx, uint8_t *base, uint32_t pl) {
    int n = (int8_t)R8(pl + PL_PLR_NO);
    if (getenv("RT_TRACE_EXTRA") && n >= 0 && n < 32) {             /* (players 9+: docs/MORE_PLAYERS.md) */
        static uint64_t t[32]; if (g_frames_presented - t[n] >= 90) { t[n] = g_frames_presented;
            rt_log("players", "player %d (actor %08X): identity %u, body %u, at %.1f,%.1f", n + 1, pl, R32(GROW_daPyMng_mPlayerType + 4 * (uint32_t)n), R32(pl + 0x14D4), RF(pl + PL_POS), RF(pl + PL_POS + 4)); } }
    if (n < 0 || n >= 8) return;
    float x = RF(pl + PL_POS), y = RF(pl + PL_POS + 4);                 /* (its feet; y up) */
    plpos[n].x = x; plpos[n].y = y; plpos[n].frame = g_frames_presented;
    int s = -1; for (int k = 0; k < NSLOT; k++) if (remotes_player_of_slot(k) == n) { s = k; break; }
    dummy_t *d = s >= 0 ? of_slot(s) : NULL;
    if (!d || (d->mode != DM_FOLLOW && d->mode != DM_BOT)) return;
    if (d->out_frame == g_frames_presented) return;
    int ground = (R32(pl + PL_BG_CROSS1) & BGC_FOOT) != 0, dir = 1, move = 1, runfar = 0;
    float ty = y;
    if (d->mode == DM_FOLLOW) {                                         /* (player 1, as it last ran) */
        if (g_frames_presented - plpos[0].frame > 30 || n == 0) { d->out = 0; d->out_frame = g_frames_presented; return; }
        float dx = plpos[0].x - x; ty = plpos[0].y;
        dir = dx < 0 ? -1 : 1;
        move = dx > 28 || dx < -28;
        runfar = dx > 120 || dx < -120;
    } else {
        if (d->back_t > 0) { d->back_t--; dir = -1; }                   /* (stuck for long: back off a little, then again) */
        runfar = 1;
    }
    uint32_t b = 0;
    if (move) b |= dir > 0 ? K_RIGHT : K_LEFT;
    if (runfar) b |= K_1;                                                  /* (run) */
    /* what's ahead: a wall (body height), a gap (no floor within 4 tiles down) */
    float ax = x + dir * 14.0f;
    int wall = move && (solid(ctx, base, ax, y + 8) || solid(ctx, base, ax, y + 22));
    int gap = move && ground;
    for (int k = 0; gap && k < 4; k++) if (standable(ctx, base, x + dir * 22.0f, y - 2 - 16.0f * k)) gap = 0;
    if (move && (x - d->lastx) * dir < 0.3f) d->stuck++; else d->stuck = 0;
    d->lastx = x;
    if (d->mode == DM_BOT && d->stuck > 90) { d->back_t = 30; d->stuck = 0; }
    d->rng = d->rng * 1103515245u + 12345u;
    int hop = d->mode == DM_BOT && ((d->rng >> 16) % 160) == 0;         /* (now and then: enemies) */
    int above = d->mode == DM_FOLLOW && ty > y + 40 && !runfar;
    if (d->jump_t > 0) { b |= K_2; d->jump_t--; if (!d->jump_t) d->cool = 5; }
    else if (d->cool > 0) d->cool--;
    else if (ground && (wall || gap || d->stuck >= 12 || hop || above)) { b |= K_2; d->jump_t = gap || runfar ? 24 : 18; }
    d->out = b; d->out_frame = g_frames_presented;
}
