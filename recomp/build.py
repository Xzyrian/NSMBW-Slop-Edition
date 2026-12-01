#!/usr/bin/env python3
"""Build the game (Windows exe) and put it in ../game - works on Windows, Linux and macOS.

    python build.py            build what changed, then deploy to ../game
    python build.py --clean    recompile everything
    python build.py --jobs 4   limit parallel compiles (default: CPU cores, fewer if memory is short)

Needs Python 3.8+ and zig's compiler as a Python package:  python -m pip install ziglang
(On Windows you can also just double-click build_windows.bat.)

Steps:
 1. generate the C code in out/ from the game + the 8-player module (skipped when nothing changed)
 2. compile out/recomp_*.c (slow the first time: ~100 big files; later only what changed)
 3. compile runtime/*.c, link nsmbw.exe
 4. copy it to ../game/nsmbw.exe with what the game needs next to it
"""
import argparse, concurrent.futures, hashlib, os, shutil, subprocess, sys, tempfile, time

ROOT = os.path.dirname(os.path.abspath(__file__))
GAME = os.environ.get('NSMBW_GAME_DIR') or os.path.normpath(os.path.join(ROOT, '..', 'game'))
OBJ = os.path.join(ROOT, 'out', 'objwin')
RUNTIME = ['rt_core', 'rt_bootscreen', 'rt_hw', 'rt_ios', 'rt_disc', 'rt_gx', 'rt_gxrender', 'rt_wiimote', 'rt_remotes', 'rt_net', 'rt_dummies', 'rt_huedup', 'rt_det', 'rt_state', 'rt_profiles', 'rt_crypto', 'rt_update', 'rt_si', 'rt_threads',
           'rt_ax', 'rt_hdtex', 'rt_aspect', 'rt_menu', 'rt_gamesetup', 'rt_title', 'rt_lyt', 'rt_mod', 'smb1_cpu', 'smb1_mario', 'smb3_physics', 'rt_retro', 'rt_sfx', 'rt_chars', 'rt_charsel', 'rt_charmdl', 'rt_charpack', 'rt_powerup', 'rt_discord', 'rt_dvd', 'rt_vi', 'rt_exi', 'rt_audio', 'rt_os', 'gm_verify', 'gm_mj2d_game', 'gm_mj2d_header', 'gm_save_mng', 'gm_info', 'gm_c_list', 'gm_f_list', 'gm_f_base', 'gm_f_manager', 'gm_s_state', 'gm_d_base', 'gm_d_actor', 'gm_d_enemy', 'gm_d_enemy_death', 'gm_d_enemy_carry', 'gm_bg', 'gm_m3d', 'gm_m3d_scene', 'gm_m3d_anm', 'gm_m_mtx', 'gm_m_heap', 'gm_m_allocator', 'gm_m_fader', 'gm_d_cc', 'gm_m_2d', 'gm_m_frustum', 'gm_s_lib', 'gm_c_lib', 'gm_m_color', 'gm_d_cd', 'gm_d_rail', 'gm_d_actorcreate', 'gm_d_wipe', 'gm_d_smallscore', 'gm_d_scene', 'gm_d_next', 'gm_d_lytbase', 'gm_d_wm', 'gm_d_stage', 'gm_d_2d', 'gm_d_res', 'gm_d_lytbuild', 'gm_d_lyttextbox', 'gm_d_message', 'gm_d_selectcursor', 'gm_d_util', 'gm_d_misc', 'gm_nw4r_ut', 'gm_egg', 'gm_nw4r_g3d', 'gm_state_ids', 'gm_prologue', 'gm_py_mng', 'gm_py_demo', 'gm_d_fukidashi', 'gm_d_fukidashi_info', 'gm_d_gamedisplay', 'gm_d_gamecom', 'gm_d_nand', 'gm_d_sc_wmap', 'gm_d_wm_se', 'gm_d_wm_subplayer', 'gm_d_wm_map', 'gm_d_wm_player', 'gm_d_course_guide', 'gm_d_course_manager', 'gm_d_select_player', 'gm_d_continue', 'gm_d_stock_item', 'gm_d_multi_course', 'gm_d_staff_credit', 'gm_d_small_score', 'gm_d_sc_stage', 'gm_py_key', 'gm_py_player', 'gm_d_player_base', 'gm_d_player', 'gm_en_enemies', 'gm_d_player_conv', 'gm_bg_scroll', 'gm_bs_bases', 'gm_eb_boss', 'gm_mj_conv', 'gm_pf_family', 'gm_wmc_worldmap', 'rt_plat_win']
# the SMB3 port: ../SMB3Disassembly/port/<name>.c, and the recompiled game that
# ../SMB3Disassembly/tools/build_smb3.py writes to ../SMB3Disassembly/out/ (smb3_*.c)
SMB3_DIR = '../SMB3Disassembly/port'
SMB3_OUT = '../SMB3Disassembly/out'
SMB3 = ['smb3_main', 'smb3_game', 'smb3_stage', 'smb3_sound', 'nes_cpu', 'nes_ppu', 'nes_apu']
def smb3_generated():
    d = os.path.join(ROOT, SMB3_OUT)
    return sorted(f[:-2] for f in os.listdir(d) if f.startswith('smb3_') and f.endswith('.c')) if os.path.isdir(d) else []
# the SMW port: ../SMWDisassembly/port/<name>.c (the SNES under it, its glue), and the recompiled
# game that ../SMWDisassembly/tools/build_smw.py writes to ../SMWDisassembly/out/ (smw_*.c)
SMW_DIR = '../SMWDisassembly/port'
SMW_OUT = '../SMWDisassembly/out'
SMW = ['smw_main', 'smw_stage', 'snes_cpu', 'snes_ppu', 'snes_apu']
def smw_generated():
    d = os.path.join(ROOT, SMW_OUT)
    return sorted(f[:-2] for f in os.listdir(d) if f.startswith('smw_') and f.endswith('.c')) if os.path.isdir(d) else []
ZCC = [sys.executable, '-m', 'ziglang', 'cc', '-target', 'x86_64-windows-gnu']
FLAGS = ['-std=gnu11', '-O2', '-fno-stack-protector', '-march=x86_64_v3', '-ffp-contract=off', '-w', '-Iruntime', '-Iout', '-I../SMB3Disassembly/port', '-I../SMB3Disassembly/out',
         '-I../SMWDisassembly/port', '-I../SMWDisassembly/out']


def say(msg): print(msg, flush=True)


def fail(msg):
    say('\nBUILD FAILED: ' + msg)
    sys.exit(1)


def check_zig():
    try:
        subprocess.run(ZCC[:3] + ['version'], check=True, capture_output=True, cwd=ROOT)
    except (subprocess.CalledProcessError, FileNotFoundError):
        fail('zig is not installed for this Python. Run:\n    "%s" -m pip install ziglang' % sys.executable)


def generate():
    """tools/gen.sh in Python: regenerate out/ when an input changed"""
    if not all(os.path.exists(os.path.join(ROOT, 'mod', f)) for f in ('d_project.rel', 'd_project_E2.imp', 'nsmbw-8p.arc')):
        subprocess.run([sys.executable, 'tools/fetch_mod.py'], check=True, cwd=ROOT)
    inputs = ['tools/recomp.py', 'tools/link_mod.py', 'tools/mod_patches.py', 'tools/mod_funcs.py', 'runtime/hle_funcs.txt',
              'orig/main.dol', 'linked/manifest.json', 'mod/d_project.rel', 'mod/d_project_E2.imp', 'config/symbols.txt']
    for d in sorted(os.listdir(os.path.join(ROOT, 'linked'))):
        if d.endswith('NP.bin'): inputs.append('linked/' + d)
    for d in sorted(os.listdir(os.path.join(ROOT, 'config'))):
        if d.startswith('d_') and d.endswith('NP'): inputs.append('config/%s/symbols.txt' % d)
    h = hashlib.md5()
    for f in inputs:
        p = os.path.join(ROOT, f)
        if os.path.exists(p):
            with open(p, 'rb') as fh: h.update(fh.read())
    stamp = h.hexdigest()
    sp = os.path.join(ROOT, 'out', '.gen_stamp_py')
    if os.path.exists(sp) and open(sp).read().strip() == stamp and os.path.exists(os.path.join(ROOT, 'out', 'recomp_table.c')):
        say('[1/4] generated code is up to date')
        return
    say('[1/4] generating C code (about a minute)...')
    os.makedirs(os.path.join(ROOT, 'out'), exist_ok=True)
    for tool in ['link_mod.py', 'mod_patches.py', 'mod_funcs.py', 'recomp.py']:
        r = subprocess.run([sys.executable, 'tools/' + tool], cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace')
        if r.returncode: fail('tools/%s:\n%s%s' % (tool, r.stdout[-2000:], r.stderr[-2000:]))
    open(sp, 'w').write(stamp)


def compile_one(src, obj):
    # (the hand-written code gets line tables: nsmbw.pdb names its functions in profiles -
    # tools/profile_win.py; the generated game code has its function names from the link alone)
    extra = ['-gline-tables-only'] if not os.path.basename(src).startswith(('recomp_', 'smb3_b', 'smw_b')) else []
    r = subprocess.run(ZCC + FLAGS + extra + ['-c', src, '-o', obj], cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode:
        if os.path.exists(obj): os.remove(obj)
        return src, r.stderr[-3000:]
    return src, None


def src_mtime(src):
    """a source's time; the SMB3 port's .c files include its .inc files (smb3_stage.c: the
    enemies, the map, the Frog suit ...), so the newest of those counts too"""
    t = os.path.getmtime(src)
    if src.startswith(SMB3_DIR):
        d = os.path.join(ROOT, SMB3_DIR)
        t = max([t] + [os.path.getmtime(os.path.join(d, f)) for f in os.listdir(d) if f.endswith('.inc')])
    return t


def compile_all(srcs, jobs, label):
    todo = []
    for src in srcs:
        obj = os.path.join(OBJ, os.path.basename(src)[:-2] + ('.c.o' if 'recomp_' in src else '.o'))
        if os.path.exists(obj) and os.path.getmtime(obj) >= src_mtime(src) and \
           (src.startswith('out') or os.path.getmtime(obj) >= newest_header): continue
        todo.append((src, obj))
    if not todo:
        say('%s: up to date' % label)
        return
    say('%s: compiling %d file(s) on %d core(s)%s' % (label, len(todo), jobs, ' - the first build takes a while' if len(todo) > 20 else ''))
    t0, done = time.time(), 0
    with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
        for src, err in ex.map(lambda t: compile_one(*t), todo):
            done += 1
            if err: fail('%s:\n%s' % (src, err))
            say('    [%d/%d] %s (%.0f s)' % (done, len(todo), os.path.basename(src), time.time() - t0))


def write_over(src, dst):
    """copy into place without renaming (renames over a shared folder leave .fuse_hidden files)"""
    with open(src, 'rb') as a, open(dst, 'wb') as b: shutil.copyfileobj(a, b)


def same(a, b):
    return os.path.exists(b) and os.path.getsize(a) == os.path.getsize(b) and open(a, 'rb').read() == open(b, 'rb').read()


SMB3_SOUND = os.path.join(ROOT, '..', 'SMB3Disassembly', 'out', 'sound')


def smb3_sound(exe):
    # SMB3's songs and sound effects in NSMBW's formats (SMB3Disassembly/port/smb3_sound.c): made by
    # the game itself from SMB3's own sound engine - only when they're not there yet for this ROM
    say('[3c] SMB3 sound (songs .brstm, sound effects .rwav)')
    r = subprocess.run([exe, '--smb3-render-sound', SMB3_SOUND], cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace')
    for l in (r.stdout or '').splitlines()[-3:]: say('    ' + l)
    if r.returncode: fail('SMB3 sound: nsmbw.exe --smb3-render-sound failed (%d)' % r.returncode)


def deploy(exe):
    say('[4/4] deploying to %s' % GAME)
    for d in ['', 'orig', 'nand', 'mod', 'ui']: os.makedirs(os.path.join(GAME, d), exist_ok=True)
    try:
        write_over(exe, os.path.join(GAME, 'nsmbw.exe'))
        say('    game\\nsmbw.exe updated')
    except PermissionError:
        alt = os.path.join(GAME, 'nsmbw_new.exe')
        write_over(exe, alt)
        say('    game\\nsmbw.exe is in use (game running?) - wrote game\\nsmbw_new.exe instead; close the game and rename it')
    for src, dst in [('orig/main.dol', 'orig/main.dol'), ('linked/d_project.bin', 'orig/d_project.bin'),
                     ('mod/nsmbw-8p.arc', 'mod/nsmbw-8p.arc'),
                     ('shaderkeys_base.bin', 'shaderkeys_base.bin')]:   # (shipped TEV configurations: compiled at start-up, rt_gxgl.inc)
        s, d = os.path.join(ROOT, src), os.path.join(GAME, dst)
        if os.path.exists(s) and not same(s, d): write_over(s, d)
    # character models / portraits from the mods in game\mod (zips): extracted when a zip is newer
    md = os.path.join(GAME, 'mod')
    zips = [os.path.join(md, f) for f in os.listdir(md) if f.lower().endswith('.zip')]
    stamp = os.path.join(md, 'characters', '.imported')
    if zips and (not os.path.exists(stamp) or max(os.path.getmtime(z) for z in zips) > os.path.getmtime(stamp)):
        if subprocess.run([sys.executable, 'tools/import_char_mods.py', '--game', GAME], cwd=ROOT).returncode:
            say('    (character mods: import failed - see above)')
        os.makedirs(os.path.dirname(stamp), exist_ok=True); open(stamp, 'w').close()
    for dp, _, fs in os.walk(os.path.join(ROOT, 'ui')):          # ui/ with subfolders (retro sprite sheets...)
        if os.sep + 'guide' in dp: continue
        for f in fs:
            if not f.lower().endswith(('.png', '.jpg', '.jpeg', '.json', '.wav')): continue
            s = os.path.join(dp, f); d = os.path.join(GAME, os.path.relpath(s, ROOT))
            os.makedirs(os.path.dirname(d), exist_ok=True)
            if same(s, d): continue
            if os.path.exists(d) and os.path.getmtime(d) > os.path.getmtime(s):   # edited in game\ui: keep it
                say('    kept game\\%s (newer than recomp\\%s - copy it there to keep it for good)' % (os.path.relpath(d, GAME), os.path.relpath(s, ROOT)))
                continue
            write_over(s, d)
    # SMB3's songs and sound effects: game files (game\\sound\\smb3) - the songs go on the disc in
    # /smb3/, the effects into NSMBW's sound archive, expanded as the game starts (rt_disc.c)
    sd = os.path.join(GAME, 'sound', 'smb3'); os.makedirs(sd, exist_ok=True)
    if os.path.isdir(SMB3_SOUND):
        for f in os.listdir(SMB3_SOUND):
            if not f.endswith(('.brstm', '.rwav')): continue
            s_, d_ = os.path.join(SMB3_SOUND, f), os.path.join(sd, f)
            if not same(s_, d_): write_over(s_, d_)
    if not os.path.exists(os.path.join(GAME, 'nand', 'shared2', 'sys', 'SYSCONF')):     # console settings, once
        subprocess.run([sys.executable, 'tools/make_nand.py', '--out', os.path.join(GAME, 'nand')], check=True, cwd=ROOT)
    disc = os.path.join(GAME, 'disc')
    ext = os.path.normpath(os.path.join(ROOT, '..', 'extracted'))
    if not os.path.exists(os.path.join(disc, 'sys', 'main.dol')) and os.path.isdir(os.path.join(ext, 'sys')):
        say('    copying the extracted disc into game\\disc (one time)')
        for d in ['sys', 'files']: shutil.copytree(os.path.join(ext, d), os.path.join(disc, d), dirs_exist_ok=True)


def build_dummies(tmp):
    """tools/dummies/nsmbw_dummies.exe: the artificial players window (docs/DUMMIES.md) - next to the game"""
    src = os.path.join(ROOT, 'tools', 'dummies', 'nsmbw_dummies.c')
    if not os.path.exists(src): return None
    out = os.path.join(tmp, 'nsmbw_dummies.exe')
    r = subprocess.run(ZCC + ['-O2', src, '-o', out, '-Wl,--subsystem,windows', '-lws2_32', '-luser32', '-lgdi32'],
                       cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode: say('    (the dummies tool did not build - see below; the game is fine)\n' + r.stderr[-1500:]); return None
    return out


newest_header = 0


def ram_gb():
    try:
        if os.name == 'nt':
            import ctypes
            class MS(ctypes.Structure):
                _fields_ = [('len', ctypes.c_ulong), ('load', ctypes.c_ulong), ('total', ctypes.c_ulonglong), ('avail', ctypes.c_ulonglong),
                            ('tp', ctypes.c_ulonglong), ('ap', ctypes.c_ulonglong), ('tv', ctypes.c_ulonglong), ('av', ctypes.c_ulonglong), ('x', ctypes.c_ulonglong)]
            m = MS(); m.len = ctypes.sizeof(MS)
            ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m))
            return m.total / 2**30
        return os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES') / 2**30
    except Exception:
        return 8.0


def default_jobs():
    """all cores, but the big generated files take up to ~1.3 GB each to compile"""
    return max(1, min(os.cpu_count() or 4, int(ram_gb() / 1.6)))


def version_ok(v):
    parts = v.split('.')
    return 1 <= len(parts) <= 4 and all(p.isdigit() and len(p) <= 4 for p in parts)


def set_version(v):
    if not version_ok(v): fail('"%s" is not a version number (like 0.2.0)' % v)
    with open(os.path.join(ROOT, 'VERSION'), 'w') as f: f.write(v + '\n')
    say('version set to %s' % v)


def next_version(cur):
    nums = [int(x) for x in cur.split('.')] if version_ok(cur) else [0, 0, 0]
    while len(nums) < 3: nums.append(0)
    return '.'.join(map(str, nums[:-1] + [nums[-1] + 1]))


def bump_version():
    """build_windows.bat: this build is the next version (0.1.17 -> 0.1.18)"""
    p = os.path.join(ROOT, 'VERSION')
    cur = open(p).read().strip() if os.path.exists(p) else '0.0.0'
    set_version(next_version(cur))


def ask_version():
    """build_windows.bat: the version number for this build (Enter keeps it, + the next one)"""
    if not sys.stdin.isatty(): return
    p = os.path.join(ROOT, 'VERSION')
    cur = open(p).read().strip() if os.path.exists(p) else '0.0.0'
    server = ''
    try:                                                    # (what players have now, if updates are set up)
        sys.path.insert(0, os.path.join(ROOT, 'tools'))
        import publish_update, urllib.request
        base = publish_update.server_folder()
        if base:
            req = urllib.request.Request(base + 'latest.txt', headers={'User-Agent': 'nsmbw-build/1'})
            with urllib.request.urlopen(req, timeout=4) as r:
                for line in r.read().decode('utf-8', 'replace').splitlines():
                    if line.startswith('version '): server = line[8:].strip()
    except Exception:
        pass
    nxt = next_version(cur)
    say('\nVersion of this build: %s%s' % (cur, ('   (players have %s)' % server) if server else ''))
    while True:
        v = input('  Enter = keep %s,  + = %s,  or type a version: ' % (cur, nxt)).strip()
        if not v: return
        if v == '+': v = nxt
        if version_ok(v): break
        say('  "%s" is not a version number (like 0.2.0)' % v)
    if v != cur: set_version(v)


def main():
    global newest_header
    ap = argparse.ArgumentParser(description='Build nsmbw.exe and deploy it to ../game')
    ap.add_argument('--jobs', '-j', type=int, default=0, help='parallel compiles (default: cores, limited by memory)')
    ap.add_argument('--clean', action='store_true', help='recompile everything')
    ap.add_argument('--no-deploy', action='store_true', help='only build (exe left in out/nsmbw.exe)')
    ap.add_argument('--publish', action='store_true', help='then publish it as an update (tools/publish_update.py; raise VERSION first)')
    ap.add_argument('--notes', default='', help='with --publish: what changed (one line)')
    ap.add_argument('--ask-publish', action='store_true', help='after building, offer to publish when VERSION is higher than the server\'s (build_windows.bat)')
    ap.add_argument('--ask-version', action='store_true', help='before building, ask for the version number (build_windows.bat)')
    ap.add_argument('--bump-version', action='store_true', help='before building, raise VERSION by one in its last number (build_windows.bat)')
    ap.add_argument('--version', default='', help='set the version number (written to VERSION) before building')
    a = ap.parse_args()
    os.chdir(ROOT)
    if a.version: set_version(a.version)
    elif a.bump_version: bump_version()
    elif a.ask_version: ask_version()
    if a.jobs <= 0: a.jobs = default_jobs()
    t0 = time.time()
    check_zig()
    generate()
    say('[1b] SMB3 (../SMB3Disassembly)')
    r = subprocess.run([sys.executable, os.path.join(ROOT, '..', 'SMB3Disassembly', 'tools', 'build_smb3.py')], cwd=ROOT)
    if r.returncode: fail('SMB3: tools/build_smb3.py failed')
    say('[1d] SMB1 (../SMB1Disassembly: SMBBase.nes for SMB1 Mario)')
    r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'smb1_embed.py')], cwd=ROOT)
    if r.returncode: fail('SMB1: tools/smb1_embed.py failed')
    say('[1c] SMW (../SMWDisassembly)')
    r = subprocess.run([sys.executable, os.path.join(ROOT, '..', 'SMWDisassembly', 'tools', 'build_smw.py')], cwd=ROOT)
    if r.returncode: fail('SMW: tools/build_smw.py failed')
    if a.clean and os.path.isdir(OBJ): shutil.rmtree(OBJ)
    os.makedirs(OBJ, exist_ok=True)
    stamp, want = os.path.join(OBJ, '.flags'), ' '.join(FLAGS) + ' | runtime: -gline-tables-only'
    if not os.path.exists(stamp) or open(stamp).read() != want:   # (compile flags changed: the hand-written code again)
        for f in os.listdir(OBJ):
            if f.endswith('.o') and not f.startswith(('recomp_', 'smb3_b', 'smw_b')): os.remove(os.path.join(OBJ, f))
        open(stamp, 'w').write(want)
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import version_header                                         # out/rt_version.h: VERSION, update server + key
    ver = version_header.write()
    url = version_header.first_line('update_url.txt'); key = version_header.first_line('update_key.pub')
    say('    version %s - updates %s' % (ver, 'from ' + url.split('?')[0] if url and key else
        'OFF in this build (%s)' % ' and '.join(x for x, ok in (('no recomp\\update_url.txt', url), ('no update key: python tools/publish_update.py keygen', key)) if not ok)))
    rt = os.path.join(ROOT, 'runtime')
    sd = os.path.join(ROOT, SMB3_DIR); wd = os.path.join(ROOT, SMW_DIR)
    newest_header = max([os.path.getmtime(os.path.join(rt, f)) for f in os.listdir(rt) if f.endswith(('.h', '.inc'))] +
                        [os.path.getmtime(os.path.join(sd, f)) for f in os.listdir(sd) if f.endswith('.h')] +
                        [os.path.getmtime(os.path.join(wd, f)) for f in os.listdir(wd) if f.endswith('.h')])
    newest_header = max(newest_header, os.path.getmtime(os.path.join(ROOT, 'out', 'recomp_funcs.h')),
                        os.path.getmtime(os.path.join(ROOT, 'out', 'rt_version.h')),
                        os.path.getmtime(os.path.join(ROOT, 'out', 'mod_grow.h')))   # (the grown tables' addresses: tools/link_mod.py)
    recomp = sorted('out/' + f for f in os.listdir('out') if f.startswith('recomp_') and f.endswith('.c'))
    compile_all(recomp, a.jobs, '[2/4] game code')
    compile_all(['runtime/%s.c' % f for f in RUNTIME] + ['%s/%s.c' % (SMB3_DIR, f) for f in SMB3] + ['%s/%s.c' % (SMW_DIR, f) for f in SMW], a.jobs, '[3/4] runtime')
    compile_all(['%s/%s.c' % (SMB3_OUT, f) for f in smb3_generated()], a.jobs, '[3b] SMB3 (recompiled)')
    compile_all(['%s/%s.c' % (SMW_OUT, f) for f in smw_generated()], a.jobs, '[3c] SMW (recompiled)')
    compile_all(['out/smb1_rom.c'], a.jobs, '[3d] SMB1 ROM')
    say('    linking...')
    tmp = tempfile.mkdtemp(prefix='nsmbw_build_')
    exe = os.path.join(tmp, 'nsmbw.exe')
    objs = sorted(os.path.join(OBJ, f) for f in os.listdir(OBJ)
                  if f.endswith('.c.o') or (f.endswith('.o') and f[:-2] in RUNTIME + SMB3 + smb3_generated() + SMW + smw_generated() + ['smb1_rom']))   # (not objects of runtime files that were removed)
    r = subprocess.run(ZCC + objs + ['runtime/nsmbw.rc', '-o', exe, '-g', '-luser32', '-lgdi32', '-lwinmm', '-lws2_32', '-lwinhttp', '-Wl,--stack,67108864',
                        # fixed load address, no ASLR: save states hold code addresses (rt_state.c)
                        '-Wl,--image-base,0x140000000', '-Wl,--no-dynamicbase'],
                       cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode: fail('link:\n' + r.stderr[-3000:])
    # the exe + its symbols kept for profiles (settings.ini profiler = 1 -> game\nsmbw_profile.txt;
    # tools/profile_win.py names the functions): out\symbols\nsmbw.exe / nsmbw.pdb
    pdb = os.path.join(tmp, 'nsmbw.pdb')
    if os.path.exists(pdb):
        sd = os.path.join(ROOT, 'out', 'symbols'); os.makedirs(sd, exist_ok=True)
        write_over(exe, os.path.join(sd, 'nsmbw.exe')); write_over(pdb, os.path.join(sd, 'nsmbw.pdb'))
    smb3_sound(exe)
    dum = build_dummies(tmp)
    if a.no_deploy:
        write_over(exe, os.path.join(ROOT, 'out', 'nsmbw.exe'))
        if dum: write_over(dum, os.path.join(ROOT, 'out', 'nsmbw_dummies.exe'))
        say('built out\\nsmbw.exe')
    else:
        deploy(exe)
        if dum:
            try: write_over(dum, os.path.join(GAME, 'nsmbw_dummies.exe')); say('    game\\nsmbw_dummies.exe updated (artificial players: docs\\DUMMIES.md)')
            except PermissionError: say('    game\\nsmbw_dummies.exe is in use - not updated (close it and build again)')
    shutil.rmtree(tmp, ignore_errors=True)
    if (a.publish or a.ask_publish) and not a.no_deploy:
        if a.publish: say('\npublishing version %s...' % ver)
        cmd = [sys.executable, 'tools/publish_update.py', 'publish', '--game', GAME] + ([] if a.publish else ['--ask'])
        if a.notes: cmd += ['--notes', a.notes]
        if subprocess.run(cmd, cwd=ROOT).returncode: fail('publishing failed (see above) - the build itself is fine')
    elif a.publish: fail('--publish publishes the game folder: leave out --no-deploy')
    say('\ndone in %.0f s' % (time.time() - t0))


if __name__ == '__main__':
    main()
