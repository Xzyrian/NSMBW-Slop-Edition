"""A character pack's player model: an unrigged model (.obj) put on an NSMBW character's skeleton,
as that character's model file - for the runtime's character packs (recomp/docs/CHARACTER_PACKS.md).

  build_char_pack.py <pack source dir> <pack out dir> --body <Character.arc> [--body <Character.arc> ...]
                     [--name <shown name>]

  e.g. build_char_pack.py spunchcharmod game/mod/characters/spunch --name Spunch
           --body extracted/files/Object/Mario.arc --body extracted/files/Object/Luigi.arc
  (the out dir's name is the character's id; character.ini and a placeholder portrait.png are
  written there the first time, and kept after)

The source dir has the model (one .obj, its .mtl and textures) and rig.json (below). For each
body given (Mario.arc, Luigi.arc: the characters whose skeleton and animations the new one uses),
<out>/<body>.brres is that character's own model file (g3d/model.brres) with:
  - every body model (Super, small, Propeller, Penguin: xB_model, SxB, PLxB, PxB) made the new
    model, skinned rigidly (one bone per vertex, as Nintendo's player bodies are) to that model's
    own skeleton, scaled to it;
  - every head model (xH_model ...) emptied (one degenerate triangle): the new model is all body;
  - the body textures (player_body.0/.1/.2, player_plbody, player_pbody) made one atlas of the
    model's textures (.1 Fire and .2 Ice lightly tinted).
Nothing else changes (materials, shaders, animations: the character's own), so the game draws and
animates it as its own model. The file is kept byte for byte and new parts are appended
(build_smb3_brres.py's machinery; models/CUSTOM_PLAYER_MODELS.md).

Rigging (rig.json, landmarks in the .obj's own units; +y up, facing +z, its left = +x; the right
side is the left mirrored):
  "root"      the hips' centre (skl_root): the model is scaled so it lands at the body's skl_root
  "spine_y"   above this, the torso follows the spine (spin); below, the hips (skl_root)
  "hip", "knee", "ankle"           the left leg's joints
  "shoulder", "elbow", "wrist"     the left arm's joints
  "arm_min_x" (optional) arm vertices nearer the middle than this stay on the torso
Each connected piece of the mesh goes to the chain (torso, a leg, an arm) most of its vertices
are nearest to; within a chain each vertex takes the bone of its segment. Because NSMBW's
animations key every bone's translation (all 262 of P_rcha's), the bones can't be moved to fit
the model: the model's limbs are moved to fit the bones instead - each arm is turned about its
shoulder to lie along the body's arm bones (T-pose) and moved so its wrist sits on the body's
wrist (hands hold items where the game expects); each leg is moved sideways so its ankle sits
over the body's ankle.
"""
import json, os, struct, sys
import numpy as np
from PIL import Image, ImageEnhance

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_smb3_brres as L
br = L.br; u32 = L.u32; s32 = L.s32


# ---------------------------------------------------------------- the .obj
def read_obj(path):
    V, VT, VN, F, mtl_file = [], [], [], {}, None
    cur = None
    for line in open(path, errors='replace'):
        s = line.split()
        if not s: continue
        if s[0] == 'v': V.append([float(x) for x in s[1:4]])
        elif s[0] == 'vt': VT.append([float(x) for x in s[1:3]])
        elif s[0] == 'vn': VN.append([float(x) for x in s[1:4]])
        elif s[0] == 'mtllib': mtl_file = ' '.join(s[1:])
        elif s[0] == 'usemtl': cur = ' '.join(s[1:]); F.setdefault(cur, [])
        elif s[0] == 'f':
            pts = []
            for p in s[1:]:
                k = (p.split('/') + ['', ''])[:3]
                pts.append(tuple(int(x) - 1 if x else -1 for x in k))
            for i in range(1, len(pts) - 1): F.setdefault(cur, []).append((pts[0], pts[i], pts[i + 1]))
    tex = {}
    if mtl_file:
        m = None
        for line in open(os.path.join(os.path.dirname(path), mtl_file), errors='replace'):
            s = line.split()
            if not s: continue
            if s[0] == 'newmtl': m = ' '.join(s[1:])
            elif s[0] == 'map_Kd': tex[m] = os.path.join(os.path.dirname(path), ' '.join(s[1:]))
    return np.array(V, float), np.array(VT, float), np.array(VN, float), F, tex


def corners(V, VT, VN, F, tex_cells, atlas_size):
    """-> per corner: position, normal, atlas UV, original vertex index; triangles"""
    P, N, UV, VI = [], [], [], []
    for m, tris in F.items():
        cell = tex_cells[m]
        for t in tris:
            a, b, c = (np.array(V[k[0]]) for k in t)
            fn = np.cross(b - a, c - a); fn /= np.linalg.norm(fn) + 1e-12
            for k in t:
                P.append(V[k[0]]); VI.append(k[0])
                N.append(VN[k[2]] if k[2] >= 0 else fn)
                u, v = VT[k[1]] if k[1] >= 0 else (0.5, 0.5)
                uv = np.clip([u, 1 - v], 0, 1)                                     # (.obj: v up; GX: down)
                UV.append([(cell[0] + uv[0] * cell[2]) / atlas_size[0], (cell[1] + uv[1] * cell[3]) / atlas_size[1]])
    P, N, UV, VI = map(np.array, (P, N, UV, VI))
    return P, N / (np.linalg.norm(N, axis=1, keepdims=True) + 1e-12), UV, VI


def atlas(tex):
    """all the model's textures side by side, each 240 square with an 8 pixel border of its edge"""
    names = list(tex)
    n = len(names); cols = 1
    while cols * cols < n: cols *= 2
    rows = (n + cols - 1) // cols
    while rows * 2 <= cols: cols //= 2; rows = (n + cols - 1) // cols
    A = Image.new('RGB', (256 * cols, 256 * rows), (0, 0, 0)); cells = {}
    for i, m in enumerate(names):
        im = Image.open(tex[m]).convert('RGB').resize((240, 240), Image.LANCZOS)
        cx, cy = 256 * (i % cols), 256 * (i // cols)
        A.paste(L.pad_edges(im, 8, 8, 8, 8), (cx, cy))
        cells[m] = (cx + 8, cy + 8, 240, 240)
    return A, cells


# ---------------------------------------------------------------- rigging
def components(VI, nverts):
    par = list(range(nverts))
    def find(a):
        while par[a] != a: par[a] = par[par[a]]; a = par[a]
        return a
    for t in VI.reshape(-1, 3):
        for k in t[1:]: par[find(k)] = find(t[0])
    return np.array([find(i) for i in range(nverts)])


def seg_dist(p, a, b):
    ab = b - a; t = np.clip(((p - a) @ ab) / (ab @ ab + 1e-12), 0, 1)
    return np.linalg.norm(p - (a + t[:, None] * ab), axis=1)


def poly_dist(p, pts):
    return np.min([seg_dist(p, pts[i], pts[i + 1]) for i in range(len(pts) - 1)], axis=0)


def mirror(x): return np.array([-x[0], x[1], x[2]])


def rot_to(a, b):
    """the rotation turning direction a onto direction b"""
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b)
    v = np.cross(a, b); c = a @ b
    if np.linalg.norm(v) < 1e-9: return np.eye(3) if c > 0 else -np.eye(3)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K * (1 / (1 + c))


def rig(V, VI, rig_cfg, bones, rep, slot):
    """-> (posed positions of the .obj's vertices in the body's space, bone name per vertex,
    rotation per vertex (for normals))"""
    R = {k: np.array(v, float) if isinstance(v, list) else v for k, v in rig_cfg.items()}
    W = {b.name: b.world[:3, 3] for b in bones}
    s = W['skl_root'][1] / R['root'][1]
    off = W['skl_root'] - R['root'] * s; off[0] = 0
    X = V * s + off                                                             # (scaled onto the body)
    lm = {k: (R[k] * s + off) for k in ('root', 'hip', 'knee', 'ankle', 'shoulder', 'elbow', 'wrist')}
    top = np.array([0, X[:, 1].max(), lm['root'][2]])
    chains = {
        'torso': [lm['root'], top],
        'leg_l': [lm['hip'], lm['knee'], lm['ankle'], lm['ankle'] * [1, 0, 1]],
        'arm_l': [lm['shoulder'], lm['elbow'], lm['wrist'], lm['wrist'] + (lm['wrist'] - lm['elbow'])],
    }
    for k in ('leg', 'arm'):
        chains[k + '_r'] = [mirror(p) for p in chains[k + '_l']]
    names = list(chains)
    D = np.stack([poly_dist(X, chains[c]) for c in names], 1)
    near = D.argmin(1)
    comp = components(VI, len(V))
    arm_min_x = R.get('arm_min_x', 0) * s
    chain_of = np.empty(len(V), int)
    for c in np.unique(comp):
        idx = np.where(comp == c)[0]
        votes = np.bincount(near[idx], minlength=len(names))
        chain_of[idx] = votes.argmax()
    for i, nm in enumerate(names):                                              # (an arm's inner end stays on the torso)
        if nm.startswith('arm'):
            sel = (chain_of == i) & (np.abs(X[:, 0]) < arm_min_x)
            chain_of[sel] = names.index('torso')
    bone = np.empty(len(V), object); rot = np.tile(np.eye(3), (len(V), 1, 1)); out = X.copy()
    spine_y = R['spine_y'] * s + off[1]
    for i, nm in enumerate(names):
        idx = np.where(chain_of == i)[0]
        if not len(idx): continue
        p = X[idx]
        if nm == 'torso':
            bone[idx] = np.where(p[:, 1] >= spine_y, 'spin', 'skl_root')
        elif nm.startswith('leg'):
            sd = nm[-1]; sg = 1 if sd == 'l' else -1
            hip, knee, ankle = (lm[k] * [sg, 1, 1] for k in ('hip', 'knee', 'ankle'))
            bone[idx] = np.where(p[:, 1] >= knee[1], 'leg_%s1' % sd, np.where(p[:, 1] >= ankle[1], 'leg_%s2' % sd, 'ankle_%s1' % sd))
            d = W['ankle_%s1' % sd] - ankle; d[1] = 0                          # (sideways onto the body's ankle)
            out[idx] = p + d
            rep.append('%s: %s %d vertices, moved %.2f sideways' % (slot, nm, len(idx), np.linalg.norm(d)))
        else:
            sd = nm[-1]; sg = 1 if sd == 'l' else -1
            sh, el, wr = (lm[k] * [sg, 1, 1] for k in ('shoulder', 'elbow', 'wrist'))
            ax = wr - sh; L_ = np.linalg.norm(ax); ax /= L_
            t = (p - sh) @ ax
            te = (el - sh) @ ax
            bone[idx] = np.where(t < te, 'arm_%s1' % sd, np.where(t < L_, 'arm_%s2' % sd, 'wrist_%s1' % sd))
            body_ax = W['wrist_%s1' % sd] - W['arm_%s1' % sd]
            Rm = rot_to(ax, body_ax)                                             # (turned into the body's arm line)
            q = (p - sh) @ Rm.T
            q = q + (W['wrist_%s1' % sd] - Rm @ (wr - sh))                     # (its wrist on the body's wrist)
            out[idx] = q; rot[idx] = Rm
            rep.append('%s: %s %d vertices, turned %.0f degrees' % (slot, nm, len(idx), np.degrees(np.arccos(np.clip((ax @ body_ax) / np.linalg.norm(body_ax), -1, 1)))))
    rep.append('%s: scale %.2f, height %.1f; torso %d vertices (%d spine)' % (slot, s, X[:, 1].max() - X[:, 1].min(), (chain_of == 0).sum(), (bone == 'spin').sum()))
    return out, bone, rot


# ---------------------------------------------------------------- the model file
def new_array(O, mo, old, kind, data, div=None):
    """L.new_array, and also for arrays kept as floats (format 4: Super's positions, normals)"""
    d = O.d
    if kind == 'colors' or u32(d, old + 0x18) != 4: return L.new_array(O, mo, old, kind, data, div)
    hsize = 0x40 if kind in ('verts', 'uvs') else 0x20
    hdr = bytearray(d[old:old + hsize])
    body = np.asarray(data, '>f4').tobytes()
    hdr[0x1C] = 0; hdr[0x1D] = 4 * data.shape[1]
    struct.pack_into('>H', hdr, 0x1E, len(data))
    if kind == 'verts': struct.pack_into('>6f', hdr, 0x20, *data.min(0), *data.max(0))
    if kind == 'uvs': struct.pack_into('>4f', hdr, 0x20, *data.min(0), *data.max(0))
    data_off = hsize if kind == 'norms' else 0x40
    blob = bytearray(bytes(hdr) + b'\0' * (data_off - hsize) + body)
    while len(blob) % 32: blob += b'\0'
    struct.pack_into('>I', blob, 0, len(blob)); struct.pack_into('>i', blob, 0x08, data_off)
    at = O.add(bytes(blob))
    O.ws32(at + 0x04, mo - at); O.ws32(at + 0x0C, L.name_abs(d, old, 0x0C) - at)
    return at


def body_slot(O, B, d0, mname, src, rig_cfg, cells, asize, rep, numbering_from=None):
    d = O.d
    M = B.models(); m = M[mname]
    if numbering_from:                                                          # (the Penguin body: Super's skeleton and matrix numbering, as the Frog: CUSTOM_PLAYER_MODELS.md)
        mb = M[numbering_from]
        for b_new, b_mb in zip(m.bones, mb.bones):
            assert b_new.name == b_mb.name
            d[b_new.off + 0x10:b_new.off + 0x5C] = d0[b_mb.off + 0x10:b_mb.off + 0x5C]
            d[b_new.off + 0x70:b_new.off + 0xD0] = d0[b_mb.off + 0x70:b_mb.off + 0xD0]
        t_new = m.info + s32(d0, m.info + 0x24); t_mb = mb.info + s32(d0, mb.info + 0x24)
        n_t = u32(d0, t_mb); assert n_t == u32(d0, t_new)
        d[t_new:t_new + 4 + 4 * n_t] = d0[t_mb:t_mb + 4 + 4 * n_t]
        nt_new, nt_mb = m.sec['defs']['NodeTree'], mb.sec['defs']['NodeTree']
        ln = m.sec['defs']['DrawOpa'] - nt_new; assert ln == mb.sec['defs']['DrawOpa'] - nt_mb
        d[nt_new:nt_new + ln] = d0[nt_mb:nt_mb + ln]
        bones = mb.bones; table = mb.bone_table; count0 = u32(d0, mb.info + 0x1C)
    else:
        bones = m.bones; table = m.bone_table; count0 = u32(d0, m.info + 0x1C)
    V, VT, VN, F, tex = src
    P, N, UV, VI = corners(V, VT, VN, F, cells, asize)
    X, bone, rot = rig(V, VI, rig_cfg, bones, rep, mname)
    bidx = {b.name: k for k, b in enumerate(bones)}
    mtx_of_bone = {b: table.index(b) for b in range(len(bones)) if b in table}
    vb = np.array([bidx[b] for b in bone])
    inv = np.array([bones[b].inv for b in vb[VI]])
    pw = X[VI]
    lp = np.einsum('nij,nj->ni', inv, np.c_[pw, np.ones(len(pw))])[:, :3]
    nw = np.einsum('nij,nj->ni', rot[VI], N)
    lnm = np.einsum('nij,nj->ni', inv[:, :3, :3], nw); lnm /= np.linalg.norm(lnm, axis=1, keepdims=True) + 1e-12
    MT = np.array([mtx_of_bone[b] for b in vb[VI]])
    C = np.ones((len(P), 4))
    TRI = np.arange(len(P)).reshape(-1, 3)[:, ::-1]                             # (.obj counter-clockwise -> GX clockwise)
    up, ip = L.uniq(lp); un, in_ = L.uniq(lnm, 4); uu, iu = L.uniq(UV); uc, ic = L.uniq(C, 3)
    mo = m.o
    g = {k: L.mdl0_section_group(d, mo, k) for k in ('verts', 'norms', 'colors', 'uvs', 'objs')}
    lim = np.abs(up).max()
    pos_frac = 11 if lim < 15.9 else 10 if lim < 31.9 else 9
    for kind, arr, extra in (('verts', up, {'div': pos_frac}), ('norms', un, {}), ('colors', uc, {}), ('uvs', uu, {})):
        name, old = list(m.sec[kind].items())[0]
        at = new_array(O, mo, old, kind, arr, **extra)
        O.w32(L.group_entry(d, g[kind], name) + 12, at - g[kind])
    old_obj = m.sec['objs']['polygon0']
    lo, hi = u32(d0, old_obj + 0x0C), u32(d0, old_obj + 0x10)
    lo = (lo & ~(3 << 9)) | (3 << 9); lo = (lo & ~(3 << 11)) | (3 << 11)
    lo = (lo & ~(3 << 13)) | ((3 if len(uc) > 255 else 2) << 13)
    hi = (hi & ~3) | (3 if len(uu) > 255 else 2)
    verts = [[{'pos': ip[k], 'nrm': in_[k], 'clr0': ic[k], 'uv0': iu[k], 'mtx': MT[k]} for k in t] for t in TRI]
    batches = []; cur = []; ids = []
    for t in verts:
        need = sorted({v['mtx'] for v in t} - set(ids))
        if len(ids) + len(need) > 8: batches.append((ids, cur)); cur = []; ids = []; need = sorted({v['mtx'] for v in t})
        ids = ids + need; cur.append(t)
    if cur: batches.append((ids, cur))
    o_at = L.new_object(O, mo, old_obj, verts, mtx_list=batches, vcd=(lo, hi), pos_frac=pos_frac)
    O.w32(L.group_entry(d, g['objs'], 'polygon0') + 12, o_at - g['objs'])
    used = {x for ids, _ in batches for x in ids}
    O.w32(m.info + 0x10, len(up)); O.w32(m.info + 0x14, len(TRI))
    O.w32(m.info + 0x1C, max(count0, max(used) + 1))
    struct.pack_into('>6f', d, m.info + 0x28, *pw.min(0), *pw.max(0))
    rep.append('%s: %d triangles, %d positions (%d fraction bits), %d matrix batches, bones %s' % (
        mname, len(TRI), len(up), pos_frac, len(batches), ' '.join(sorted(set(bone)))))
    return pw


def empty_head(O, B, d0, hname, rep):
    d = O.d; m = B.models()[hname]; mo = m.o
    g = L.mdl0_section_group(d, mo, 'objs')
    for oname, old in m.sec['objs'].items():
        lo, hi = u32(d0, old + 0x0C), u32(d0, old + 0x10)
        v = {k: 0 for k in ('pos', 'nrm', 'clr0', 'clr1') + tuple('uv%d' % i for i in range(8))}
        if lo & 1: lo &= ~1                                                    # (no matrix index: none loaded)
        at = L.new_object(O, mo, old, [[v, v, v]], vcd=(lo, hi))
        O.w32(L.group_entry(d, g, oname) + 12, at - g)
    O.w32(m.info + 0x14, len(m.sec['objs']))
    rep.append('%s: emptied (%d objects)' % (hname, len(m.sec['objs'])))


def tint(img, rgb, k):
    a = np.asarray(img, float); return Image.fromarray(np.clip(a * (1 - k) + np.array(rgb) * k * a.mean(2, keepdims=True) / 128, 0, 255).astype(np.uint8))


def build(arc, src, rig_cfg, A, cells, out, rep):
    B = br.Brres(arc); d0 = B.d; O = L.Out(d0)
    M = B.models()
    C = next(c for c in 'MLKY' if c + 'B_model' in M)
    slots = [(C + 'B_model', None), ('S' + C + 'B_model', None), ('PL' + C + 'B_model', None), ('P' + C + 'B_model', C + 'B_model')]
    for mname, num in slots:
        if mname in M: body_slot(O, B, d0, mname, src, rig_cfg, cells, A.size, rep, num)
    for hname in [n for n in M if n.endswith('H_model')]: empty_head(O, B, d0, hname, rep)
    root = L.u16(d0, 0xC); tgroup = [fo for name, fo in br.group(d0, root + 8) if name == 'Textures(NW4R)'][0]
    tg = B.folders['Textures(NW4R)']
    imgs = {'player_body.0': A, 'player_body.1': tint(A, (255, 120, 90), 0.25), 'player_body.2': tint(A, (120, 190, 255), 0.25),
            'player_plbody': A, 'player_pbody': A}
    for tname, img in imgs.items():
        if tname not in tg: continue
        at = L.new_tex0(O, 0, tg[tname], img)
        O.w32(L.group_entry(O.d, tgroup, tname) + 12, at - tgroup)
    rep.append('textures: %s (%dx%d atlas, CMPR)' % (', '.join(t for t in imgs if t in tg), A.size[0], A.size[1]))
    O.align(32); O.w32(0x08, len(O.d))
    open(out, 'wb').write(bytes(O.d))
    rep.append('wrote %s (%d KB)' % (out, len(O.d) // 1024))


def placeholder_portrait(path, name):
    """a white plate with the name (as recomp/tools/make_char_portraits.py's: alpha 254 marks a
    placeholder); paint over it - any size works, 150 x 150 matches the game's"""
    from PIL import ImageDraw, ImageFont
    font = None
    for f in ('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 'C:/Windows/Fonts/arialbd.ttf'):
        if os.path.exists(f): font = ImageFont.truetype(f, 22); break
    font = font or ImageFont.load_default()
    im = Image.new('RGBA', (150, 150), (0, 0, 0, 0)); dr = ImageDraw.Draw(im)
    dr.rounded_rectangle((8, 8, 141, 141), 18, fill=(250, 250, 250, 254), outline=(60, 60, 60, 255), width=3)
    w = dr.textlength(name, font=font)
    dr.text(((150 - w) / 2, 62), name, fill=(40, 40, 40, 255), font=font)
    im.save(path)


def main():
    args = sys.argv[1:]
    def opt(k, dflt=None):
        if k in args: i = args.index(k); v = args[i + 1]; del args[i:i + 2]; return v
        return dflt
    name = opt('--name')
    bodies = []
    while '--body' in args:
        i = args.index('--body'); bodies.append(args[i + 1]); del args[i:i + 2]
    src_dir, out_dir = args[:2]
    rig_cfg = json.load(open(os.path.join(src_dir, 'rig.json')))
    objs = [os.path.join(dp, f) for dp, _, fs in os.walk(src_dir) for f in fs if f.lower().endswith('.obj')]
    assert len(objs) == 1, 'one .obj in the source: %s' % objs
    V, VT, VN, F, tex = read_obj(objs[0])
    for m in F: assert m in tex, 'material %s has no texture' % m
    A, cells = atlas({m: tex[m] for m in F})
    os.makedirs(out_dir, exist_ok=True)
    rep = ['%s: %d vertices, %d triangles, materials %s' % (os.path.basename(objs[0]), len(V), sum(map(len, F.values())), list(F))]
    for arc in bodies:
        bname = os.path.splitext(os.path.basename(arc))[0].lower()
        build(arc, (V, VT, VN, F, tex), rig_cfg, A, cells, os.path.join(out_dir, bname + '.brres'), rep)
    pid = os.path.basename(os.path.normpath(out_dir))
    ini = os.path.join(out_dir, 'character.ini')
    if not os.path.exists(ini):                                                # (kept once written: edit it freely)
        first = os.path.splitext(os.path.basename(bodies[0]))[0].lower()
        open(ini, 'w').write('; character pack (recomp/docs/CHARACTER_PACKS.md) - delete this folder and the character is gone\n'
                             'name = %s\nbody = %s\n' % (name or pid, first))
        rep.append('wrote %s' % ini)
    por = os.path.join(out_dir, 'portrait.png')
    if not os.path.exists(por):
        placeholder_portrait(por, name or pid); rep.append('wrote %s (placeholder)' % por)
    for r in rep: print('  ' + r)


if __name__ == '__main__':
    main()
