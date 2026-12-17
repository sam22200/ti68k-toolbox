#!/usr/bin/env python3
"""ti3ds PC checks (make test): the core boots the Titanium image the same way twice, a variable
sent by our link lands in the VAT (read by ti-mem over the API, as on the 3DS), a state round trip
replays identically, a TiEmu .sav imports, and the HTTP API answers. Needs the local Titanium
image (tools/tiemu/89t, not in git): skipped without it."""
import json
import os
import socket
import struct
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
T3 = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(T3))
EXE = os.path.join(T3, 'build/ti3ds-pc')
sys.path.insert(0, os.path.join(REPO, 'tools/bin'))
os.environ['TI3DS_CLOCK'] = '1800000000'       # the calculator clock's start: replays are exact
TI3DS = os.path.join(REPO, 'tools/bin/ti-3ds')


def profile():
    common = subprocess.run(['git', '-C', REPO, 'rev-parse', '--git-common-dir'], capture_output=True, text=True).stdout.strip()
    for p in (os.path.join(REPO, 'tools/tiemu/89t'),
              os.path.join(os.path.dirname(os.path.abspath(os.path.join(REPO, common))), 'tools/tiemu/89t')):
        if os.path.isdir(p):
            return p
    return None


fails = 0


def check(name, ok, detail=''):
    global fails
    print(f"{'ok  ' if ok else 'FAIL'} {name}{(': ' + detail) if detail else ''}")
    fails += not ok


def run(*args):
    r = subprocess.run([EXE, IMG, *args], capture_output=True, text=True, timeout=600)
    if r.returncode:
        print(r.stderr)
    return '\n'.join(l for l in r.stdout.splitlines() if not l.startswith('UAE:'))


def mkvar(path, name, payload, archived):
    """A single-variable .89y file holding payload (an OTH variable), archived or not."""
    data = struct.pack('>H', len(payload) + 1) + payload + b'\xF8'          # size, data, OTH tag
    block = b'\0\0\0\0' + data + struct.pack('<H', sum(data) & 0xFFFF)
    head = (b'**TI89**\x01\x00' + b'main'.ljust(8, b'\0') + b'ti3ds test'.ljust(40, b'\0') + struct.pack('<H', 1)
            + struct.pack('<I8sBBH', 0x52, name.ljust(8, b'\0'), 0x1C, 3 if archived else 0, 0)
            + struct.pack('<I', 0x52 + len(block)) + b'\xA5\x5A')
    open(path, 'wb').write(head + block)


TOKEN = ''


def api(port, method, path, body=None, raw=False):
    r = urllib.request.Request(f'http://127.0.0.1:{port}{path}', data=body, method=method)
    if TOKEN:
        r.add_header('X-TI3DS-Token', TOKEN)
    with urllib.request.urlopen(r, timeout=300) as f:
        d = f.read()
    return d if raw else json.loads(d)


def verify_checks(tmp, base, later):
    """The bug-fix verification set: ti-3ds bugs verify-push sends a fixed state as a T3SD against
    the console's pushed build with the report's words and thumbnail; the console lists it, loads
    it (rebuilt from the base on its SD), takes a verdict, and verify-pull brings it to triage.json."""
    import shutil
    root, bugs, rid = os.path.join(tmp, 'vroot'), os.path.join(tmp, 'bugs'), '0123456789abcdef'
    os.makedirs(os.path.join(root, 'builds/test'))
    shutil.copy(base, os.path.join(root, 'builds/test/state.t3s'))
    d = os.path.join(bugs, rid)
    os.makedirs(d)
    json.dump({'report_id': rid, 'title': 'chapter-01_04-12_ABC_01', 'description': 'Ramza reste bloqué\nau tour 3',
               'created_at': '2026-12-04T10:00:00'}, open(os.path.join(d, 'report.json'), 'w'))
    json.dump({'status': 'fixed', 'severity': 'moyen', 'notes': 'fixed in abc1234, the turn order'}, open(os.path.join(d, 'triage.json'), 'w'))
    run('--load', later, '--shot', os.path.join(d, 'screenshot.png'))
    shutil.copy(later, os.path.join(d, 'verify.t3s'))
    s = socket.socket(); s.bind(('127.0.0.1', 0)); port = s.getsockname()[1]; s.close()
    srv = subprocess.Popen([EXE, IMG, '--load', base, '--serve', str(port), '--realtime'], env=dict(os.environ, TI3DS_ROOT=root),
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    env = dict(os.environ, TI3DS_HOST=f'127.0.0.1:{port}', TI3DS_TOKEN='', TI3DS_BUGS=bugs)
    cli = lambda *a: subprocess.run([TI3DS, 'bugs', *a], env=env, capture_output=True, text=True, timeout=300)
    global TOKEN
    tok, TOKEN = TOKEN, ''
    try:
        for _ in range(100):
            try:
                api(port, 'GET', '/status'); break
            except OSError:
                time.sleep(0.1)
        api(port, 'PUT', '/config', b'base_state=builds/test/state.t3s')
        api(port, 'POST', '/pause')
        r = cli('verify-push', rid[:6])
        items = api(port, 'GET', '/verify')['items']
        vs = os.path.join(root, 'verify', rid, 'state.t3s')
        th = os.path.join(root, 'verify', rid, 'thumb.bin')
        check('verify-push: T3SD state, thumbnail, the report\'s words and the fix note on the console',
              r.returncode == 0 and len(items) == 1 and items[0]['desc'] == 'Ramza reste bloqué au tour 3'
              and open(vs, 'rb').read(4) == b'T3SD' and os.path.getsize(vs) * 4 < os.path.getsize(later)
              and os.path.getsize(th) == 8 + 160 * 100 * 2 and 'fix=fixed in abc1234' in open(os.path.join(root, 'verify', rid, 'info.txt')).read(),
              (r.stdout + r.stderr).strip()[-200:])
        want = run('--load', later, '--hash').split()
        api(port, 'POST', f'/verify/load?id={rid}')
        ram = api(port, 'GET', '/mem?addr=0&len=0', raw=True)
        h = 2166136261
        for x in ram:
            h = ((h ^ x) * 16777619) & 0xffffffff
        os.rename(os.path.join(root, 'builds/test/state.t3s'), os.path.join(root, 'gone.t3s'))
        try:
            api(port, 'POST', f'/verify/load?id={rid}'); refused = ''
        except urllib.error.HTTPError as e:
            refused = json.loads(e.read()).get('error', '')
        os.rename(os.path.join(root, 'gone.t3s'), os.path.join(root, 'builds/test/state.t3s'))
        check('the console loads the T3SD (rebuilt from its base): same RAM; a missing base refused',
              len(want) > 3 and f'{h:08x}' == want[3] and 'missing' in refused, f'{h:08x} / {want[3:4]} / {refused}')
        api(port, 'POST', f'/verify/verdict?id={rid}&verdict=ok&note=corrig%C3%A9')
        it = api(port, 'GET', '/verify')['items'][0]
        r = cli('verify-pull')
        t = json.load(open(os.path.join(d, 'triage.json'), encoding='utf-8'))
        md = open(os.path.join(bugs, 'REPORT.md'), encoding='utf-8').read()
        check('verdict on the console, verify-pull -> triage.json and REPORT.md',
              it['verdict'] == 'ok' and it['note'] == 'corrigé' and not it['sent'] and t.get('verified') == 'ok'
              and t.get('verified_note') == 'corrigé' and t.get('status') == 'fixed' and '| OK |' in md,
              str((it, t.get('verified'), (r.stdout + r.stderr).strip()[-300:])))
        r = cli('verify-clear', '--all')
        check('verify-clear empties the set', r.returncode == 0 and not api(port, 'GET', '/verify')['items'], r.stderr[-100:])
    finally:
        TOKEN = tok
        srv.kill()


def main():
    global IMG
    p = profile()
    IMG = p and os.path.join(p, '.tiemu/images/TI89Titanium_OS.img')
    if not IMG or not os.path.exists(IMG):
        print('skip: no Titanium image (tools/tiemu/89t/.tiemu/images)')
        return 0
    tmp = tempfile.mkdtemp(prefix='ti3ds-test-')

    a, b = run('--frames', '300', '--hash'), run('--frames', '300', '--hash')
    lcd = lambda s: s.split()[1] if s.startswith('lcd') else s
    check('boot to HOME, same LCD twice', lcd(a) == lcd(b) and lcd(a) != '', f'{lcd(a)} / {lcd(b)}')

    st = os.path.join(tmp, 'home.t3s')
    run('--frames', '300', '--save', st)
    one = run('--load', st, '--frames', '120', '--hash').split()
    two = run('--load', st, '--frames', '120', '--hash').split()
    check('state round trip replays identically', one[:6] == two[:6] and len(one) >= 6, f'{one[1:4]} / {two[1:4]}')

    sav = os.path.join(p, 'states/hw3/.tiemu/state.sav')
    if os.path.exists(sav):
        out = run('--tiemu', sav, '--frames', '30', '--hash')
        check('TiEmu x86-64 .sav import', out.startswith('lcd'), out.strip())
        back = os.path.join(tmp, 'back.sav')                     # ti-push: a ti3ds state for TiEmu
        a = run('--load', st, '--frames', '30', '--hash', '--tiemu-out', back, sav).split()
        b = run('--tiemu', back, '--hash').split()
        check('TiEmu .sav export re-imports to the same RAM', len(a) > 3 and a[2:4] == b[2:4], f'{a[2:4]} / {b[2:4]}')

    # the API, served by the PC host exactly as on the 3DS
    s = socket.socket(); s.bind(('127.0.0.1', 0)); port = s.getsockname()[1]; s.close()
    env = dict(os.environ, TI3DS_ROOT=os.path.join(tmp, 'root'))
    srv = subprocess.Popen([EXE, IMG, '--load', st, '--pair-code', '4711', '--serve', str(port), '--realtime'], env=env,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(100):
            try:
                api(port, 'GET', '/status'); break
            except OSError:
                time.sleep(0.1)
        stt = api(port, 'GET', '/status')
        check('API /status', stt.get('calc') == 'TI-89 Titanium', stt.get('calc'))
        png = api(port, 'GET', '/screen.png?scale=2', raw=True)
        check('API /screen.png', png[:8] == b'\x89PNG\r\n\x1a\n' and len(png) > 1000, f'{len(png)} bytes')
        api(port, 'PUT', '/config', b'scale=1\nfilter=2')
        check('API /config', api(port, 'GET', '/config').get('filter') == '2')
        api(port, 'PUT', '/fs/builds/t/x.bin', b'hello')
        check('API /fs put/get', api(port, 'GET', '/fs/builds/t/x.bin', raw=True) == b'hello')

        env3 = dict(os.environ, TI_TARGET='3ds', TI3DS_HOST=f'127.0.0.1:{port}')
        for archived in (False, True):
            f = os.path.join(tmp, f'v{int(archived)}.89y')
            name = b'ti3dsa' if archived else b'ti3dsr'
            mkvar(f, name, os.urandom(3000), archived)
            r = api(port, 'POST', '/send', open(f, 'rb').read())
            w = subprocess.run([os.path.join(REPO, 'tools/bin/ti-mem'), 'wait', f, '--timeout', '10'],
                               env=env3, capture_output=True, text=True)
            check(f"link send ({'archived' if archived else 'RAM'}) lands in the VAT (ti-mem over HTTP)",
                  r.get('ok') and w.returncode == 0, (w.stdout + w.stderr).strip()[-80:])

        try:
            api(port, 'POST', '/pair?code=0000&gateway=http%3A%2F%2F127.0.0.1%3A1&name=t'); bad = False
        except urllib.error.HTTPError as e:
            bad = e.code == 403
        tok = api(port, 'POST', '/pair?code=4711&gateway=http%3A%2F%2F127.0.0.1%3A1&name=test')['token']
        try:
            api(port, 'GET', '/status'); refused = False
        except urllib.error.HTTPError as e:
            refused = e.code == 401
        global TOKEN
        TOKEN = tok
        ok = api(port, 'GET', '/status')
        check('pairing: wrong code refused, token required then accepted', bad and refused and ok.get('paired'), ok.get('pc'))
        cpu = api(port, 'GET', '/cpu')
        check('API /cpu (remote debug registers)', len(cpu.get('d', [])) == 8 and cpu.get('pc'), cpu.get('pc'))
        log = api(port, 'GET', '/log?n=20', raw=True).decode()
        check('API /log journal', 'paired with test' in log, log.splitlines()[-1] if log else '')
        api(port, 'POST', '/pause')
        api(port, 'POST', '/state/save?name=t')
        r1 = api(port, 'GET', '/mem?addr=0&len=262144', raw=True)
        h1 = api(port, 'GET', '/status')['lcd_hash']
        api(port, 'POST', '/keys', b'HOME CLEAR "1+2" ENTER'); api(port, 'POST', '/wait')
        h2 = api(port, 'GET', '/status')['lcd_hash']
        api(port, 'POST', '/state/load?name=t')
        r2 = api(port, 'GET', '/mem?addr=0&len=262144', raw=True)
        check('keys change the screen, state load restores the RAM', h1 != h2 and r1 == r2, f'{h1} {h2}')
        # paused, the input queue moves with emulated frames only: the host taking its time
        # between /keys and /wait (a loaded PC) must not shorten or drop the press
        api(port, 'POST', '/keys', b'1'); api(port, 'POST', '/wait')
        k1 = api(port, 'GET', '/mem?addr=0&len=262144', raw=True)
        api(port, 'POST', '/state/load?name=t')
        api(port, 'POST', '/keys', b'1'); time.sleep(0.3); api(port, 'POST', '/wait')
        k2 = api(port, 'GET', '/mem?addr=0&len=262144', raw=True)
        api(port, 'POST', '/state/load?name=t')
        check('paused: a key press does not depend on host time', k1 == k2 and k1 != r1)
        # in-emulator measurement (src/monitor.c): a watched value's change is an event, /until
        # stops on it, AMS errors are caught at ER_throwVar, the heap is walked
        api(port, 'POST', '/watch?name=probe&addr=4c10&len=1')
        api(port, 'POST', '/frames?n=2')
        api(port, 'POST', '/mem?addr=19472', b'\x5a')                  # 0x4c10: an LCD byte
        u = api(port, 'POST', '/until?name=probe&op=eq&value=90&max=10')
        ev = api(port, 'GET', '/events?since=0')['events']
        check('watch event and /until', u.get('met') and any(e['text'].endswith('-> 90') for e in ev),
              f"{u} {[e['text'] for e in ev][-2:]}")
        # Flash patched in place (the Studio's effect preview rewrites an archived descriptor):
        # the Titanium's last Flash bytes, written then restored
        fl = 0x800000 + 0x3FFFF0
        was = api(port, 'GET', f'/mem?addr={fl}&len=4', raw=True)
        api(port, 'POST', f'/mem?addr={fl}', b'FX01')
        now = api(port, 'GET', f'/mem?addr={fl}&len=4', raw=True)
        api(port, 'POST', f'/mem?addr={fl}', was)
        check('a Flash write lands in place', now == b'FX01' and api(port, 'GET', f'/mem?addr={fl}&len=4', raw=True) == was,
              f'{was!r} -> {now!r}')
        api(port, 'POST', '/keys', b'HOME CLEAR "(" ENTER'); api(port, 'POST', '/wait'); api(port, 'POST', '/frames?n=60')
        ev = api(port, 'GET', '/events?since=0')['events']
        check('an AMS error becomes an event', any(e['text'].startswith('AMS error') for e in ev),
              str([e['text'] for e in ev][-1:]))
        api(port, 'POST', '/keys', b'ESC'); api(port, 'POST', '/wait')
        hp = api(port, 'GET', '/heap')
        check('AMS heap walked', hp.get('ok') and 0 < hp['max_block'] <= hp['free'] < 262144, str(hp))
        api(port, 'POST', '/profile?on=1'); api(port, 'POST', '/frames?n=10'); api(port, 'POST', '/profile?on=0')
        pr = api(port, 'GET', '/profile'); api(port, 'POST', '/profile?free=1')
        check('profiler: cycles per address, ROM time charged to its RAM caller',
              pr['total'] > 0 and sum(c for _, c in pr['ram']) + sum(c for _, c in pr['rom']) + pr['other'] == pr['total']
              and sum(c for _, c in pr['sites']) == sum(c for _, c in pr['rom']) + pr['other'],
              f"{pr['total']} cycles, {len(pr['ram'])} RAM / {len(pr['rom'])} ROM addresses")
        d = api(port, 'POST', '/datasheet?on=1')
        check('datasheet cycles switch', d.get('datasheet') == 1 and api(port, 'POST', '/datasheet?on=0')['datasheet'] == 0)
    finally:
        srv.kill()
    r = subprocess.run([os.path.join(T3, 'test/check_replay.sh'), IMG, st, str(port + 1)], capture_output=True, text=True)
    check('timeline and pre-roll replays end on the recorded RAM', r.returncode == 0, r.stdout.strip().splitlines()[-1] if r.stdout else r.stderr)

    # bug-report states as T3SD deltas against a pushed build: small, rebuilt byte for byte by the gateway
    if os.path.exists(sav):
        import importlib.util
        spec = importlib.util.spec_from_file_location('gw', os.path.join(T3, 'gateway.py'))
        gw = importlib.util.module_from_spec(spec); spec.loader.exec_module(gw)
        base, later, delta = (os.path.join(tmp, n) for n in ('base.t3s', 'later.t3s', 'later.t3sd'))
        run('--tiemu', sav, '--frames', '10', '--save', base)
        run('--load', base, '--keys', 'HOME CLEAR', '--frames', '120', '--save', later)
        run('--t3sd', later, base, 'builds/test/state.t3s', delta)
        b = open(base, 'rb').read()
        os.makedirs(os.path.join(tmp, 'gw/.bases'), exist_ok=True)
        open(os.path.join(tmp, 'gw/.bases', f'{gw._fnv(b):08x}.t3s'), 'wb').write(b)
        full = gw.rebuild_t3sd(os.path.join(tmp, 'gw'), open(delta, 'rb').read())
        check('T3SD delta state rebuilt byte for byte', full == open(later, 'rb').read()
              and os.path.getsize(delta) * 4 < os.path.getsize(later), f'{os.path.getsize(later)} -> {os.path.getsize(delta)} bytes')
        verify_checks(tmp, base, later)
    print('all passed' if not fails else f'{fails} failed')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
