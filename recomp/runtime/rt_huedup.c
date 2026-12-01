/* rt_huedup.c - the look of characters 9-32 (docs/MORE_PLAYERS.md, stage 2).
 *
 * With more than 8 players, players 9-32 have character identities 9-32 of their own (their own
 * lives, coins, power-up: daPyMng_c's tables by character, grown to 33; 8 is never an identity -
 * the game's "nobody"). Identity t plays on body t & 7 (PT_BODY: Mario, Luigi, the Toads,
 * Toadette...: what the game builds and animates) and looks like it with a hue shift by its group
 * (PT_GROUP: t >> 3, 32 -> 1): 1 +90 degrees, 2 +180, 3 +270.
 *
 * The shift is in the textures: the body's model file (the ResFile dPlayerMdl_c::loadResources
 * picked: the game's, or a character pack's) is copied and every texture in the copy is turned
 * (RGB565, RGB5A3, RGBA8 pixels; CMPR blocks' two end colours, keeping the block's mode; the
 * palettes of CI4/CI8/CI14 textures; grey formats as they are), then set up as the game sets up
 * a model file (ResFile::Init, Bind). One copy per (file, group), kept for the run.
 *
 * The copies are above MEM2 (0x94000000-0x98000000: mapped, unused by the game, in the
 * renderer's reach), outside save states. This file's variables are not part of a save state
 * either (no RT_STATE_FILE), so the copies and the list of them stay as they are when a state
 * is loaded or rolled back. (Not covered: a save state loaded in a new run of the game, with
 * players 9+ in it - their models would point at copies not made yet.) */
#include "rt.h"
#include "mod_grow.h"
#include <math.h>

#define HUE_MEM        0x94000000u
#define HUE_MEM_END    0x98000000u
#define HUE_SCRATCH    (HUE_MEM_END - 0x100)
#define A_RESFILE_INIT 0x8023A590u   /* nw4r::g3d::ResFile::Init() */
#define A_RESFILE_BIND 0x8023A350u   /* nw4r::g3d::ResFile::Bind(ResFile) */
#define PM_PLAYER_NO   0x150
#define PM_RES_MODEL   0x20C

static uint32_t hue_next = HUE_MEM;
typedef struct { uint32_t src, group, copy; } hcopy_t;
static hcopy_t copies[64]; static int ncopies;

/* ---- a colour turned by deg degrees (HSV) */
static void hue_rgb(int *r, int *g, int *b, float deg) {
    float R = *r / 255.0f, Gc = *g / 255.0f, B = *b / 255.0f;
    float mx = fmaxf(R, fmaxf(Gc, B)), mn = fminf(R, fminf(Gc, B)), d = mx - mn;
    if (d < 1e-4f) return;                                      /* (grey: as it is) */
    float h;
    if (mx == R) h = fmodf((Gc - B) / d, 6.0f); else if (mx == Gc) h = (B - R) / d + 2.0f; else h = (R - Gc) / d + 4.0f;
    h = h * 60.0f + deg; h = fmodf(h, 360.0f); if (h < 0) h += 360.0f;
    float s = d / mx, v = mx, c = v * s, x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f)), m = v - c, rr, gg, bb;
    if (h < 60) { rr = c; gg = x; bb = 0; } else if (h < 120) { rr = x; gg = c; bb = 0; } else if (h < 180) { rr = 0; gg = c; bb = x; }
    else if (h < 240) { rr = 0; gg = x; bb = c; } else if (h < 300) { rr = x; gg = 0; bb = c; } else { rr = c; gg = 0; bb = x; }
    *r = (int)lroundf((rr + m) * 255.0f); *g = (int)lroundf((gg + m) * 255.0f); *b = (int)lroundf((bb + m) * 255.0f);
}
static uint16_t hue_565(uint16_t c, float deg) {
    int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2);
    hue_rgb(&r, &g, &b, deg);
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
static uint16_t hue_5a3(uint16_t c, float deg) {
    int r, g, b;
    if (c & 0x8000) {                                           /* RGB555 */
        r = (c >> 10) & 31; g = (c >> 5) & 31; b = c & 31;
        r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); b = (b << 3) | (b >> 2);
        hue_rgb(&r, &g, &b, deg);
        return (uint16_t)(0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
    }
    r = (c >> 8) & 15; g = (c >> 4) & 15; b = c & 15;          /* A3 RGB444 */
    r *= 17; g *= 17; b *= 17;
    hue_rgb(&r, &g, &b, deg);
    return (uint16_t)((c & 0x7000) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4));
}

/* ---- the textures in a model file (in guest memory at f) */
static uint32_t tex_size(uint32_t fmt, uint32_t w, uint32_t h) {
    uint32_t bw, bh, bb = 32;
    switch (fmt) {
    case 0: case 8: case 14: bw = 8; bh = 8; break;            /* I4, CI4, CMPR */
    case 1: case 2: case 9: bw = 8; bh = 4; break;             /* I8, IA4, CI8 */
    case 3: case 4: case 5: case 10: bw = 4; bh = 4; break;    /* IA8, RGB565, RGB5A3, CI14 */
    case 6: bw = 4; bh = 4; bb = 64; break;                    /* RGBA8 */
    default: return 0;
    }
    return ((w + bw - 1) / bw) * ((h + bh - 1) / bh) * bb;
}
static void hue_cmpr_sub(uint32_t a, float deg) {               /* one 4x4 CMPR block (8 bytes) */
    uint16_t c0 = R16(a), c1 = R16(a + 2);
    int four = c0 > c1;
    uint16_t n0 = hue_565(c0, deg), n1 = hue_565(c1, deg);
    uint32_t idx = R32(a + 4);
    if (four ? n0 <= n1 : n0 > n1) {                            /* (the order flipped: swap the ends, renumber, so the block keeps its mode) */
        uint16_t t = n0; n0 = n1; n1 = t;
        uint32_t out = 0;
        for (int k = 0; k < 16; k++) {
            uint32_t v = (idx >> (2 * k)) & 3;
            if (four) v = v ^ 1;                                /* (0<->1, 2<->3) */
            else if (v < 2) v ^= 1;                             /* (0<->1; 2 the middle, 3 clear: kept) */
            out |= v << (2 * k);
        }
        idx = out;
    }
    if (four && n0 == n1) { if (n0 < 0xFFFF) n0++; else n1--; }   /* (equal ends would change the mode) */
    W16(a, n0); W16(a + 2, n1); W32(a + 4, idx);
}
static void hue_texture(uint32_t data, uint32_t fmt, uint32_t w, uint32_t h, uint32_t images, float deg) {
    for (uint32_t lv = 0; lv < images && w && h; lv++) {
        uint32_t n = tex_size(fmt, w, h);
        if (fmt == 4) for (uint32_t i = 0; i < n; i += 2) W16(data + i, hue_565(R16(data + i), deg));
        else if (fmt == 5) for (uint32_t i = 0; i < n; i += 2) W16(data + i, hue_5a3(R16(data + i), deg));
        else if (fmt == 6) for (uint32_t t = 0; t < n; t += 64) for (int k = 0; k < 16; k++) {
            int r = R8(data + t + 2 * k + 1), g = R8(data + t + 32 + 2 * k), b = R8(data + t + 32 + 2 * k + 1);
            hue_rgb(&r, &g, &b, deg);
            W8(data + t + 2 * k + 1, (uint8_t)r); W8(data + t + 32 + 2 * k, (uint8_t)g); W8(data + t + 32 + 2 * k + 1, (uint8_t)b);
        }
        else if (fmt == 14) for (uint32_t i = 0; i < n; i += 8) hue_cmpr_sub(data + i, deg);
        data += n; w = w > 1 ? w / 2 : 1; h = h > 1 ? h / 2 : 1;
        if (fmt == 14 && (w < 8 || h < 8)) { /* (CMPR mips below a block: still whole blocks) */ }
    }
}
static void hue_palette(uint32_t plt, float deg) {              /* a PLT0 section */
    uint32_t fmt = R32(plt + 0x18), n = R16(plt + 0x1C), data = plt + R32(plt + 0x10);
    for (uint32_t i = 0; i < n; i++) {
        if (fmt == 1) W16(data + 2 * i, hue_565(R16(data + 2 * i), deg));
        else if (fmt == 2) W16(data + 2 * i, hue_5a3(R16(data + 2 * i), deg));
    }
}
/* the entries of a brres index group at g: fn(data address) for each (the first entry is the group's root) */
static void group_each(uint32_t g, void (*fn)(uint32_t, float), float deg, int depth) {
    uint32_t n = R32(g + 4);
    for (uint32_t i = 1; i <= n; i++) {
        uint32_t e = g + 8 + 16 * i;
        int32_t off = (int32_t)R32(e + 12);
        if (!off) continue;
        uint32_t d = g + (uint32_t)off;
        if (depth) { fn(d, deg); continue; }
        uint32_t no = R32(e + 8);
        const char *name = no ? (const char *)G(g + no) : "";
        if (!strcmp(name, "Textures(NW4R)") || !strcmp(name, "Palettes(NW4R)")) group_each(d, fn, deg, 1);
    }
}
static int textures_seen, palettes_seen;
static uint32_t sect[256]; static int nsect;                    /* (the copy's TEX0 / PLT0 sections) */
static void hue_section(uint32_t s, float deg) {
    if (nsect < 256 && (!memcmp(G(s), "TEX0", 4) || !memcmp(G(s), "PLT0", 4))) sect[nsect++] = s;
    if (!memcmp(G(s), "TEX0", 4)) {
        uint32_t data = s + R32(s + 0x10);
        uint32_t w = R16(s + 0x1C), h = R16(s + 0x1E), fmt = R32(s + 0x20), images = R32(s + 0x24);
        if (images == 0) images = 1;
        hue_texture(data, fmt, w, h, images, deg); textures_seen++;
    } else if (!memcmp(G(s), "PLT0", 4)) { hue_palette(s, deg); palettes_seen++; }
}

/* the hue-shifted copy of model file src for group (1-3): its address, 0 if none */
static uint32_t hue_copy(ppc_context *ctx, uint8_t *base, uint32_t src, uint32_t group) {
    for (int i = 0; i < ncopies; i++) if (copies[i].src == src && copies[i].group == group) return copies[i].copy;
    if (memcmp(G(src), "bres", 4)) return 0;
    uint32_t n = R32(src + 8), at = (hue_next + 31) & ~31u;
    if (n < 16 || at + n > HUE_SCRATCH || ncopies >= (int)(sizeof copies / sizeof copies[0])) { rt_log("players", "hue copy of %08X: no room", src); return 0; }
    memcpy(G(at), G(src), n); hue_next = at + n;
    float deg = 90.0f * (float)group;
    textures_seen = palettes_seen = 0;
    uint32_t root = at + R16(at + 0xC);                          /* ("root" section; its index group at +8) */
    nsect = 0;
    if (!memcmp(G(root), "root", 4)) group_each(root + 8, hue_section, deg, 0);
    /* the model's materials were bound to the original's textures (absolute pointers, which a bound
       file keeps: Bind leaves bound ones alone): those pointing at one of the original's texture /
       palette sections (or its data) point at the copy's */
    int moved = 0;
    for (uint32_t o = 0; o + 4 <= n; o += 4) {
        uint32_t v = R32(at + o);
        if (v < src || v >= src + n) continue;
        for (int k = 0; k < nsect; k++) {
            uint32_t so = sect[k] - at, dof = R32(sect[k] + 0x10);
            if (v == src + so || v == src + so + dof) { W32(at + o, v - src + at); moved++; break; }
        }
    }
    W32(HUE_SCRATCH, at); W32(HUE_SCRATCH + 4, at);              /* (as the game's loader: Init, then Bind to itself) */
    rt_gcall(ctx, base, A_RESFILE_INIT, 1, HUE_SCRATCH);
    rt_gcall(ctx, base, A_RESFILE_BIND, 2, HUE_SCRATCH, HUE_SCRATCH + 4);
    copies[ncopies++] = (hcopy_t){src, group, at};
    rt_log("players", "model file %08X, group %u (+%.0f degrees): copy at %08X, %u KB, %d textures, %d palettes, %d bound pointers moved",
           src, group, deg, at, n / 1024, textures_seen, palettes_seen, moved);
    return at;
}

/* dPlayerMdl_c::loadResources' end (rt_charmdl.c): a model of a player with identity 8+ gets its
   file's hue-shifted copy */
void huedup_model(ppc_context *ctx, uint8_t *base, uint32_t mdl) {
    int pn = (int8_t)R8(mdl + PM_PLAYER_NO);
    if (pn < 0 || pn >= MAX_PLAYERS) return;
    uint32_t t = R32(GROW_daPyMng_mPlayerType + 4 * (uint32_t)pn);
    if (!PT_IS_DUP(t)) return;
    uint32_t src = R32(mdl + PM_RES_MODEL);
    if (!src) return;
    uint32_t c = hue_copy(ctx, base, src, PT_GROUP(t));
    if (c) W32(mdl + PM_RES_MODEL, c);
}
