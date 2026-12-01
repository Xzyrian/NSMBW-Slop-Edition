#!/usr/bin/env python3
"""Statically link the 8-player module (d_project.rel + the USA rev 2 import table; see
THIRD_PARTY_NOTICES.md) at a fixed address, the way its loader + OSLinkFixed would at runtime.

Output: linked/d_project.bin (image from MOD_BUF) and an entry in linked/mod.json.
The module's save file names and its crash screen's link to its issue tracker are replaced
with this port's (rename_strings), so the game's NAND sees nsmbw-save*.json directly.
"""
import json, os, re, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
MOD_BUF = 0x81800000   # just past the end of MEM1: free in the runtime's 1 GB guest map

R_ADDR32, R_ADDR24, R_ADDR16, R_LO, R_HI, R_HA, R_ADDR14 = 1, 2, 3, 4, 5, 6, 7
R_REL24, R_REL14 = 10, 11
R_NOP, R_SECTION, R_END = 201, 202, 203


# save files: "<name>-nsmbw[-old|-tmp].json" -> "nsmbw-save[-old|-tmp].json", the short
# "<name>.json" (for consoles that limit file names) -> "nsmbws.json"; always the same length
# or shorter (the rest is zero-filled), so nothing moves
SAVE_NAME = re.compile(rb'(?<=\0)(/tmp/|/)?([a-z]+)(-nsmbw)?(-old|-tmp)?\.json\0')
ISSUES_URL = re.compile(rb'(?<=\0)https://github\.com/[\w.-]+/nsmbw-project/issues\0')


def rename_strings(img):
    img = bytearray(img); n = 0
    for m in list(SAVE_NAME.finditer(bytes(img))):
        new = (m.group(1) or b'') + (b'nsmbw-save' if m.group(3) else b'nsmbws') + (m.group(4) or b'') + b'.json'
        old = m.group(0)
        if new + b'\0' == old: continue
        img[m.start():m.end()] = new + b'\0' * (len(old) - len(new)); n += 1
    for m in list(ISSUES_URL.finditer(bytes(img))):
        new = b'see nsmbw_log.txt'
        img[m.start():m.end()] = new + b'\0' * (len(m.group(0)) - len(new)); n += 1
    if n: print(f'{n} module strings renamed')
    return bytes(img)


# ---- more than 8 players (docs/MORE_PLAYERS.md): the module's 8-entry tables, given MAX_PLAYERS entries
# in new memory (GROW_BUF; the module's loader scratch ends at 0x81862D00, rt_mod.c checks). Every relocation
# into a table follows it there. A pointer to "table - element" (the load-with-update loop idiom) is the same
# address as the word before the table, so for that one the instruction decides (grow_idiom).
MAX_PLAYERS = 32
# character identities: 0-7 the game's, 9-32 the duplicates (body t & 7, hue group t >> 3 - 32: group 1);
# 8 is never one: the game uses 8 (PLAYER_TYPE_e::COUNT) for "nobody" (star coins, checkpoints, saves)
TABLE_ENTRIES = 33
GROW_BUF = 0x81868000
GROW_END = 0x81870000
#           name                          address     element  (8 entries; by player or by character)
GROW = [('daPyMng_mPlayerEntry',          0x8185E890, 4),
        ('daPyMng_m_playerID',            0x8185E8B4, 4),
        ('daPyMng_m_yoshiID',             0x8185E8D4, 4),
        ('daPyMng_mCourseInList',         0x8185E8F4, 4),
        ('daPyMng_m_yoshiColor',          0x8185E914, 1),
        ('daPyMng_m_yoshiFruit',          0x8185E91C, 4),
        ('daPyMng_mPlayerType',           0x8185E93C, 4),
        ('daPyMng_mPlayerMode',           0x8185E95C, 4),
        ('daPyMng_mCreateItem',           0x8185E97C, 4),
        ('daPyMng_mCoin',                 0x8185E99C, 4),
        ('daPyMng_m_quakeTimer',          0x8185E9BC, 4),
        ('daPyMng_m_quakeEffectFlag',     0x8185E9DC, 4),
        ('daPyMng_m_star_time',           0x8185EAD0, 2),
        ('daPyMng_m_star_count',          0x8185EAE0, 2),
        ('daPyMng_mDeathCount',           0x8185EAF0, 4),
        ('daPyMng_mRest',                 0x81851D8C, 4)]


def grow_layout():
    out, a = [], GROW_BUF
    for name, old, el in GROW:
        a = (a + 3) & ~3
        out.append((name, old, el, a)); a += el * TABLE_ENTRIES
    if a > GROW_END: raise SystemExit('GROW: out of room')
    return out


def _dform(w):
    """a D-form load / store: (opcode, rD, rA, d, update) or None"""
    op = w >> 26
    if op in (32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 48, 49, 50, 51, 52, 53, 54, 55):
        d = w & 0xFFFF; d = d - 0x10000 if d & 0x8000 else d
        return op, (w >> 21) & 31, (w >> 16) & 31, d, op & 1
    return None


def grow_idiom(d, fo, el):
    """the instruction at file offset fo (addi rD, rA, X@l, or lis's partner) makes a pointer that a
    load/store-with-update then steps by el: 1 (so X is "table - el")"""
    w = struct.unpack_from('>I', d, fo)[0]
    if w >> 26 != 14: return 0                                # addi
    rd = (w >> 21) & 31
    for k in range(1, 48):
        if fo + 4 * k + 4 > len(d): break
        x = struct.unpack_from('>I', d, fo + 4 * k)[0]
        if x == 0x4E800020: break                              # blr
        f = _dform(x)
        if f and f[2] == rd and f[4] and f[3] == el: return 1
        if f and f[2] == rd and not f[4]: return 0             # (an ordinary access off it: a pointer into the word before)
        if (x >> 26) in (14, 15) and ((x >> 21) & 31) == rd: break
        if f and not (f[0] & 4) and f[1] == rd and f[0] < 48: break   # (a load into it)
    return 0


def grow_target(S, fo, d, layout):
    """where a relocation to S points once the tables have grown (S itself if not into one)"""
    for name, old, el, new in layout:
        if old <= S < old + 8 * el: return new + (S - old)
    for name, old, el, new in layout:
        if S == old - el and fo is not None and grow_idiom(d, fo, el): return new - el
    return S


def load(rel_path, imp_path):
    d = bytearray(open(rel_path, 'rb').read())
    h = struct.unpack('>IIIIIIIIIIIIBBBBIII', d[:0x40])
    mid, ns, so, bss_size, imp_off, imp_size = h[0], h[3], h[4], h[8], h[10], h[11]
    pro_s, epi_s, unr_s, pro, epi, unr = h[12], h[13], h[14], h[16], h[17], h[18]
    align, bss_align, fix = struct.unpack('>III', d[0x40:0x4C])
    imps = [struct.unpack_from('>II', d, imp_off + 8 * k) for k in range(imp_size // 8)]
    first_ext = next(off for m, off in imps if m < 0x100)
    d = d[:first_ext] + open(imp_path, 'rb').read()
    secs = []
    for i in range(ns):
        off, sz = struct.unpack_from('>II', d, so + 8 * i)
        secs.append((off & ~1, sz, bool(off & 1)))
    fix32 = (fix + 31) & ~31
    bss_addr = MOD_BUF + fix32
    def sec_addr(i):
        off, sz, _ = secs[i]
        return MOD_BUF + off if off else (bss_addr if sz else 0)
    return dict(d=d, id=mid, secs=secs, imps=imps, sec_addr=sec_addr, bss_addr=bss_addr, bss_size=bss_size,
                fix=fix, entry=lambda s, o: sec_addr(s) + o, pro=(pro_s, pro), epi=(epi_s, epi), unr=(unr_s, unr))


def main():
    man = json.load(open(os.path.join(ROOT, 'linked', 'manifest.json')))
    order = ['.text', '.ctors', '.dtors', '.rodata', '.data', '.bss']
    rels = {}
    for m in man:
        a = {s['name']: s['addr'] for s in m['sections']}
        rels[m['id']] = [None] + [a.get(n) for n in order]
    M = load(os.path.join(ROOT, 'mod', 'd_project.rel'), os.path.join(ROOT, 'mod', 'd_project_E2.imp'))
    d, secs = M['d'], M['secs']
    stats = {}
    self_relocs = []          # (patched address, target) for analysis
    layout = grow_layout(); moved = 0
    # the HA half of an address follows its LO half's decision: the first LO / ADDR16 relocation after it
    # (same target, same section) that reads the register lis set
    ha_partner = {}
    if True:
        pend = {}
        for mod_id, off in M['imps']:
            if mod_id != M['id']: continue
            p = off; cur_sec = None; cur = 0
            while True:
                o, typ, sec, add = struct.unpack_from('>HBBI', d, p); p += 8
                cur += o
                if typ == R_END: break
                if typ == R_SECTION: cur_sec = sec; cur = 0; continue
                if typ == R_NOP: continue
                S = (M['sec_addr'](sec) + add) & 0xFFFFFFFF
                fo = secs[cur_sec][0] + cur
                if typ in (R_HA, R_HI):
                    w = struct.unpack_from('>I', d, fo - 2)[0]
                    pend[((w >> 21) & 31, S)] = fo
                elif typ in (R_LO, R_ADDR16):
                    w = struct.unpack_from('>I', d, fo - 2)[0]
                    key = ((w >> 16) & 31, S)
                    if key in pend: ha_partner[pend.pop(key)] = fo
    for mod_id, off in M['imps']:
        p = off; cur_sec = None; cur = 0; n = 0
        while True:
            o, typ, sec, add = struct.unpack_from('>HBBI', d, p); p += 8
            cur += o
            if typ == R_END: break
            if typ == R_SECTION: cur_sec = sec; cur = 0; continue
            if typ == R_NOP: continue
            if mod_id == M['id']: S = M['sec_addr'](sec) + add
            elif mod_id == 0: S = add
            else:
                base = rels[mod_id][sec]
                if base is None: raise SystemExit(f'import into module {mod_id} section {sec} unknown')
                S = base + add
            S &= 0xFFFFFFFF
            fo = secs[cur_sec][0] + cur; P = MOD_BUF + fo
            if mod_id == M['id'] and typ not in (R_REL24, R_REL14):
                ins = fo - 2 if typ in (R_HA, R_HI, R_LO, R_ADDR16) else None
                if typ in (R_HA, R_HI): ins = ha_partner.get(fo, fo) - 2
                S2 = grow_target(S, ins, d, layout)
                if S2 != S: moved += 1; S = S2
            if typ == R_ADDR32: struct.pack_into('>I', d, fo, S)
            elif typ == R_ADDR16 or typ == R_LO: struct.pack_into('>H', d, fo, S & 0xFFFF)
            elif typ == R_HI: struct.pack_into('>H', d, fo, S >> 16)
            elif typ == R_HA: struct.pack_into('>H', d, fo, ((S + 0x8000) >> 16) & 0xFFFF)
            elif typ == R_REL24:
                w = struct.unpack_from('>I', d, fo)[0]; struct.pack_into('>I', d, fo, (w & ~0x03FFFFFC) | ((S - P) & 0x03FFFFFC))
            elif typ == R_REL14:
                w = struct.unpack_from('>I', d, fo)[0]; struct.pack_into('>I', d, fo, (w & ~0xFFFC) | ((S - P) & 0xFFFC))
            elif typ == R_ADDR24:
                w = struct.unpack_from('>I', d, fo)[0]; struct.pack_into('>I', d, fo, (w & ~0x03FFFFFC) | (S & 0x03FFFFFC))
            else: raise SystemExit(f'unhandled relocation type {typ}')
            self_relocs.append((P, S, typ, mod_id)); n += 1
        stats[mod_id] = n
    out = os.path.join(ROOT, 'linked'); os.makedirs(out, exist_ok=True)
    write_grow_header(d, M, layout, moved)
    img = rename_strings(bytes(d[:M['fix']]))
    open(os.path.join(out, 'd_project.bin'), 'wb').write(img)
    names = {1: '.text', 2: '.data'}
    sections = []
    for i, (off, sz, ex) in enumerate(secs):
        if not sz: continue
        sections.append({'name': '.text' if ex else ('.bss' if not off else '.data'), 'addr': M['sec_addr'](i), 'size': sz,
                         'kind': 'text' if ex else ('bss' if not off else 'data'), 'file_off': off})
    info = {'name': 'd_project', 'id': M['id'], 'image': 'd_project.bin', 'load_addr': MOD_BUF, 'image_size': len(img),
            'sections': sections, 'prolog': M['entry'](*M['pro']), 'epilog': M['entry'](*M['epi']),
            'unresolved': M['entry'](*M['unr'])}
    json.dump(info, open(os.path.join(out, 'mod.json'), 'w'), indent=1)
    json.dump([[p, s, t, m] for p, s, t, m in self_relocs], open(os.path.join(out, 'mod_relocs.json'), 'w'))
    print('d_project linked at', hex(MOD_BUF), 'relocs per import:', {hex(k) if k > 4 else k: v for k, v in stats.items()})
    for s in sections: print(f"  {s['name']:6s} {s['addr']:08X} +{s['size']:#x}")
    print('  prolog', hex(info['prolog']))


def write_grow_header(d, M, layout, moved):
    """out/mod_grow.h: the grown tables' addresses (GROW_<name>, old: GROW_<name>_OLD) and their first values
    (an initialised table's 8 entries, then entry k % 8 again: rt_mod.c copies them in at load)"""
    bss = M['bss_addr']
    L = ['/* generated by tools/link_mod.py: the module tables given MAX_PLAYERS entries (docs/MORE_PLAYERS.md) */',
         '#pragma once', '#define MAX_PLAYERS %d' % MAX_PLAYERS, '#define LOCAL_PLAYERS 8',
         '#define TABLE_ENTRIES %d     /* (player 0-31, character identity 0-7 and 9-32) */' % TABLE_ENTRIES,
         '#define PT_BODY(t)  ((uint32_t)(t) & 7u)                     /* (an identity\'s body: the game\'s character it plays as) */',
         '#define PT_GROUP(t) ((uint32_t)(t) == 32u ? 1u : (uint32_t)(t) >> 3)   /* (its hue group: 0 the game\'s own, 1-3) */',
         '#define PT_IS_DUP(t) ((uint32_t)(t) >= 9u && (uint32_t)(t) <= 32u)',
         '#define GROW_BUF 0x%08Xu' % GROW_BUF, '#define GROW_END 0x%08Xu' % GROW_END, '#define GROW_MOVED %d' % moved]
    inits = []
    for name, old, el, new in layout:
        L.append('#define GROW_%-30s 0x%08Xu   /* was 0x%08X, %d-byte entries */' % (name, new, old, el))
        L.append('#define GROW_%-30s 0x%08Xu' % (name + '_OLD', old))
        if old < bss:                                              # initialised (.data): its values, repeated
            fo = old - MOD_BUF; e = bytes(d[fo:fo + 8 * el])
            if any(e): inits.append((new, b''.join(e[(k % 8) * el:(k % 8 + 1) * el] for k in range(TABLE_ENTRIES))))
    L.append('static const struct { unsigned addr, n; const unsigned char *b; } mod_grow_init[] = {')
    for a, b in inits: L.append('    {0x%08Xu, %d, (const unsigned char *)"%s"},' % (a, len(b), ''.join('\\x%02x' % c for c in b)))
    L.append('    {0, 0, 0}};')
    os.makedirs(os.path.join(ROOT, 'out'), exist_ok=True)
    hp, txt = os.path.join(ROOT, 'out', 'mod_grow.h'), '\n'.join(L) + '\n'
    if not os.path.exists(hp) or open(hp).read() != txt: open(hp, 'w').write(txt)   # (only when it changes: everything that includes it is rebuilt)
    print('grown tables: %d (to %d entries), %d relocations moved' % (len(layout), MAX_PLAYERS, moved))


if __name__ == '__main__':
    main()
