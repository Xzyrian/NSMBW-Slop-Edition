/* rt_charpack.c - character packs (docs/CHARACTER_PACKS.md).
 *
 * A character pack is a folder game/mod/characters/<id>/ holding a character.ini:
 *
 *     name    = Spunch            ; shown in the character select (default: the id)
 *     body    = mario             ; the player type it plays as: physics, voice, animations, HUD
 *                                 ; (mario luigi blue_toad yellow_toad toadette purple_toadette
 *                                 ;  orange_toad black_toad). It borrows that body like Goomba
 *                                 ; does: another one if a player already has it.
 *     family  = mario             ; optional: shown as a variant on that character's grid tile
 *     variant = Spunch            ; optional: its name on the variant row
 *
 * and beside it the model files, one per body it can be drawn on: <body>.brres (mario.brres,
 * luigi.brres - that character's g3d/model.brres with the new model in it: models/tools/
 * build_char_pack.py), and optionally portrait.png. rt_charmdl.c gives a pack character's player
 * its <body>.brres; on a body it has no file for, it looks like that body.
 *
 * The folders are read once, in name order, and appended to the built-in roster - so the same
 * packs give the same roster indices. (Online play and save states keep characters by index:
 * every PC in a game needs the same packs.) This file's variables are deliberately not part of
 * a save state (no RT_STATE_FILE): the roster is the same for the whole run. */
#include "rt.h"
#include "rt_charpack.h"
#include <dirent.h>
#include <ctype.h>

extern const chara_t chars_builtin[];      /* rt_chars.c */
extern const int chars_builtin_count;

static chara_t roster[CHARS_MAX];
static int count = -1;
static char strs[CHARS_MAX][4][64];       /* id, name, family, variant */

static const char *const BODY_NAMES[] = {"mario", "luigi", "blue_toad", "yellow_toad", "toadette", "purple_toadette", "orange_toad", "black_toad"};
static int body_of(const char *s) { for (int i = 0; i < 8; i++) if (!strcmp(s, BODY_NAMES[i])) return i; return -1; }

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}
static int cmp_names(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/* one pack: 1 if added */
static int read_pack(const char *dir, const char *id) {
    if (count >= CHARS_MAX) { rt_log("chars", "pack %s: the roster is full (%d)", id, CHARS_MAX); return 0; }
    if (strlen(id) >= 64) return 0;
    for (int i = 0; i < count; i++) if (!strcmp(roster[i].id, id)) { rt_log("chars", "pack %s: a character with that id exists", id); return 0; }
    char path[1400]; snprintf(path, sizeof path, "%s/%s/character.ini", dir, id);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    int k = count;
    char (*s)[64] = strs[k];
    snprintf(s[0], 64, "%s", id); snprintf(s[1], 64, "%s", id); s[2][0] = s[3][0] = 0;
    chara_t c = {s[0], s[1], -1, 0, 0, 0, 0, 1};
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char *h = strpbrk(line, ";#"); if (h) *h = 0;
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0;
        char *key = trim(line), *val = trim(eq + 1);
        for (char *p = key; *p; p++) *p = (char)tolower((unsigned char)*p);
        if (!strcmp(key, "name") && *val) snprintf(s[1], 64, "%s", val);
        else if (!strcmp(key, "body")) {
            for (char *p = val; *p; p++) *p = (char)tolower((unsigned char)*p);
            int b = body_of(val);
            if (b < 0) rt_log("chars", "pack %s: unknown body '%s' (Mario's used)", id, val); else c.prefer = b;
        }
        else if (!strcmp(key, "family") && *val) { snprintf(s[2], 64, "%s", val); c.family = s[2]; }
        else if (!strcmp(key, "variant") && *val) { snprintf(s[3], 64, "%s", val); c.variant = s[3]; }
    }
    fclose(f);
    roster[count++] = c;
    rt_log("chars", "pack %s: \"%s\" on %s's body (character %d)", id, c.name, BODY_NAMES[c.prefer], k);
    return 1;
}

static void init(void) {
    count = 0;
    for (int i = 0; i < chars_builtin_count && count < CHARS_MAX; i++) { roster[count] = chars_builtin[i]; roster[count].pack = 0; count++; }
    char dir[1200]; snprintf(dir, sizeof dir, "%s/mod/characters", g_root);
    DIR *d = opendir(dir); if (!d) return;
    char *names[256]; int n = 0; struct dirent *e;
    while ((e = readdir(d)) && n < 256) if (e->d_name[0] != '.') names[n++] = strdup(e->d_name);
    closedir(d);
    qsort(names, (size_t)n, sizeof *names, cmp_names);
    int packs = 0;
    for (int i = 0; i < n; i++) { packs += read_pack(dir, names[i]); free(names[i]); }
    /* a family that names no character there is ignored (its own tile) */
    for (int i = chars_builtin_count; i < count; i++) if (roster[i].family) {
        int ok = 0; for (int j = 0; j < count; j++) if (j != i && !strcmp(roster[j].id, roster[i].family)) ok = 1;
        if (!ok) { rt_log("chars", "pack %s: no character '%s' for its family", roster[i].id, roster[i].family); roster[i].family = 0; }
    }
    if (packs) rt_log("chars", "%d character pack%s, %d characters", packs, packs == 1 ? "" : "s", count);
}

const chara_t *chars_roster(void) { if (count < 0) init(); return roster; }
int chars_roster_count(void) { if (count < 0) init(); return count; }
int chars_pack_path(int c, const char *file, char *out, int n) {
    const chara_t *r = chars_roster();
    if (c < 0 || c >= count || !r[c].pack) return 0;
    snprintf(out, (size_t)n, "%s/mod/characters/%s/%s", g_root, r[c].id, file);
    return 1;
}
