/* rt_charpack.h - character packs (docs/CHARACTER_PACKS.md): the roster is the built-in
 * characters (rt_chars.c) and then one per folder game/mod/characters/<id>/ with a
 * character.ini. No folder (or no character.ini): no character. */
#ifndef RT_CHARPACK_H
#define RT_CHARPACK_H
typedef struct {
    const char *id, *name;
    int body;            /* its own player type, or -1: borrows one */
    int prefer;          /* the body to borrow first (body < 0) */
    int style;
    const char *family;  /* singleplayer grid (rt_charsel.c): one tile per family - the id of the
                            family's first character, or 0: its own family */
    const char *variant; /* its name on the family's variant row (0: "Normal") */
    int pack;            /* 1: from a character pack (its files in mod/characters/<id>/) */
} chara_t;
#define CHARS_MAX 32     /* (rt_chars.c's per-character tables: portraits, tiles) */

const chara_t *chars_roster(void);       /* built-in, then the packs (read on the first call) */
int chars_roster_count(void);
/* a pack character's file, mod/characters/<id>/<file> (0: not a pack character) */
int chars_pack_path(int c, const char *file, char *out, int n);
#endif
