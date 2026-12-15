#!/usr/bin/env python3
"""The battle compiled ONCE per flag set, for the checks that probe it (campaign/Makefile).

A battle check used to `#include "battle.c"` and compile the whole game (9,000 lines, 286
includes, ~6 s of code generation) for 200 lines of its own. Here the game is compiled once
per distinct flag set into OUT/battle.a, and OUT/battle.h gives a check everything it saw
before -- every type, macro, variable and function of the battle, its `static` ones included
-- as declarations only. The check, compiled with the SAME flags, links the archive:

  OUT/probe.c   the prelude every check had (stdio, stdlib, string, rt_sw.h, the campaign
                defines) then `#include "SRC"`, as the checks wrote it
  OUT/battle.o  probe.c at the given flags; every file-scope `static` of the battle made
                global (objcopy), so a check's reference reaches the game's own object
  OUT/battle.a  battle.o with rt_core.o and rt_sw.o at the same flags
  OUT/battle.h  probe.c preprocessed: the battle's own files (the repository's but the
                runtime's: games/fft, lib/) with every
                function body and variable initializer taken out, `static` dropped and
                `extern` added; the files outside (libc, the runtime) re-included by path;
                then every macro the check saw after `#include "SRC"` (gcc -dM)

A check opts in with, in place of its `#include "battle.c"`:

    #ifdef FFT_PROBE
    #include FFT_PROBE
    #else
    #include "battle.c"
    #endif

and is built with -DFFT_PROBE='"OUT/battle.h"' and OUT/battle.a. Every run preprocesses
(~0.5 s) and rebuilds only when the preprocessed text, the flags or this script changed
(OUT/stamp): a change to any file the battle includes is a different text.

    probe_build.py --src battle.c --out x/probe/ship [--define NAME]... -- CC FLAGS...

A static named as a libc function stops the build (made global, it would replace libc's for
the whole program); a name clash with the runtime's objects stops the link.
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
RUNTIME = os.path.join(ROOT, 'runtime')         # its headers: re-included as they are
PRELUDE = ['<stdio.h>', '<stdlib.h>', '<string.h>', '"%s"' % os.path.join(RUNTIME, 'platform-sw', 'rt_sw.h')]
MARKER = re.compile(r'^# (\d+) "((?:[^"\\]|\\.)*)"((?: \d)*)\s*$')
STORAGE = {'static', 'inline', '__inline', '__inline__'}
IDENT = re.compile(r'[A-Za-z_]\w*')


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode:
        sys.stderr.write(r.stderr)
        sys.exit('probe_build: failed: %s' % ' '.join(cmd))
    return r.stdout


def is_own(path):
    if path.startswith('<'):
        return False
    p = os.path.realpath(path)
    return p.startswith(ROOT + os.sep) and not p.startswith(RUNTIME + os.sep)


def items(text):
    """Split C text into top-level items: (kind, text) with kind 'fn' (a definition: the
    text up to its body) or 'decl' (a declaration, ';' included)."""
    out, start, i, n = [], 0, 0, len(text)
    depth, eq0, last = 0, False, ''
    while i < n:
        c = text[i]
        if c in '"\'':                                  # a literal: skip it whole
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == '\\' else 1
            i = j + 1
            last = c
            continue
        if c in '([':
            depth += 1
        elif c in ')]':
            depth -= 1
        elif c == '{':
            if depth == 0 and last == ')' and not eq0:  # a function's body: skip it
                head = text[start:i]
                d, j = 1, i + 1
                while d:
                    ch = text[j]
                    if ch in '"\'':
                        k = j + 1
                        while text[k] != ch:
                            k += 2 if text[k] == '\\' else 1
                        j = k + 1
                        continue
                    d += (ch == '{') - (ch == '}')
                    j += 1
                out.append(('fn', head))
                start, i, eq0, last = j, j, False, '}'
                continue
            depth += 1
        elif c == '}':
            depth -= 1
        elif depth == 0 and c == '=':
            eq0 = True
        elif depth == 0 and c == ';':
            out.append(('decl', text[start:i + 1]))
            start, eq0 = i + 1, False
        if not c.isspace():
            last = c
        i += 1
    if text[start:].strip():
        sys.exit('probe_build: unterminated item: %r' % text[start:start + 200])
    return out


def top_tokens(text):
    """(start, end, token) of identifiers and '=' / ',' at bracket depth 0."""
    i, n, depth = 0, len(text), 0
    while i < n:
        c = text[i]
        if c in '"\'':
            j = i + 1
            while text[j] != c:
                j += 2 if text[j] == '\\' else 1
            i = j + 1
            continue
        if c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
        elif depth == 0:
            m = IDENT.match(text, i)
            if m:
                yield m.start(), m.end(), m.group()
                i = m.end()
                continue
            if c in '=,':
                yield i, i + 1, c
        i += 1


def declaration(kind, text):
    """The item as a declaration of the battle's object, or None to drop it."""
    s = text.strip()
    if kind == 'decl' and (s == ';' or re.match(r'(__extension__\s+)?(typedef|_Static_assert)\b', s)):
        return s if s != ';' else None
    # a tag alone (struct X {...}; enum {...}; struct X;): nothing to link, kept as written
    if kind == 'decl' and re.match(r'(struct|union|enum)\b', s):
        body = s[:-1].rstrip()
        if body.endswith('}') or re.fullmatch(r'(struct|union|enum)\s+\w+', body):
            return s
    toks = list(top_tokens(s if kind == 'fn' else s[:-1]))
    cut = []                                        # spans to remove
    for a, b, t in toks:
        if t in STORAGE:
            cut.append((a, b))
    if kind == 'decl':                              # initializers: '=' to the next ',' or the end
        end = len(s) - 1
        for k, (a, b, t) in enumerate(toks):
            if t == '=':
                nxt = next((x for x, _, u in toks[k + 1:] if u == ','), end)
                cut.append((a, nxt))
    body = s if kind == 'fn' else s[:-1]
    for a, b in sorted(cut, reverse=True):
        body = body[:a] + body[b:]
    body = re.sub(r'__attribute__\s*\(\(\s*(always_inline|gnu_inline)\s*\)\)', '', body).strip()
    if not any(t == 'extern' for _, _, t in top_tokens(body)):
        body = 'extern ' + body
    return body + ';'


def header(pre, own_macros):
    """battle.h from probe.c's preprocessed text."""
    out = ['// Generated by games/fft/tools/probe_build.py: the battle as declarations. Do not edit.']
    stack, buf = [], []                             # the file stack, own text pending

    def flush():
        if buf:
            for kind, t in items(''.join(buf)):
                d = declaration(kind, t)
                if d:
                    out.append(d)
            buf.clear()

    for line in pre.splitlines(keepends=True):
        m = MARKER.match(line)
        if m:
            path, flags = m.group(2), m.group(3).split()
            if '1' in flags:                        # entering a file
                outer_own = bool(stack) and stack[-1][1] and all(o for _, o in stack)
                own = is_own(path) if (not stack or all(o for _, o in stack)) else False
                if outer_own and not own:           # a header outside the battle: by path
                    flush()
                    out.append('#include "%s"' % os.path.realpath(path))
                stack.append((path, own))
            elif '2' in flags:                      # back to an including file
                while stack and stack[-1][0] != path:
                    stack.pop()
            elif not stack:
                stack.append((path, is_own(path)))
            continue
        if stack and all(o for _, o in stack):
            if line.startswith('#pragma'):
                flush()
                out.append(line.rstrip())
            else:
                buf.append(line)
    flush()
    out.append('// The macros the check saw after the battle.')
    out += own_macros
    return '\n'.join(out) + '\n'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--define', action='append', default=[], help='a #define before SRC, as the checks write it')
    ap.add_argument('cc', nargs=argparse.REMAINDER)
    a = ap.parse_args()
    cc = a.cc[1:] if a.cc[:1] == ['--'] else a.cc
    os.makedirs(a.out, exist_ok=True)
    src = os.path.realpath(a.src)
    probe = os.path.join(a.out, 'probe.c')
    text = ''.join('#include %s\n' % h for h in PRELUDE)
    text += ''.join('#define %s\n' % d for d in a.define) + '#include "%s"\n' % src
    if not os.path.exists(probe) or open(probe).read() != text:
        open(probe, 'w').write(text)
    pre = run(cc + ['-E', probe])
    key = hashlib.sha256('\0'.join(cc + [pre, open(__file__).read()]).encode()).hexdigest()
    stamp = os.path.join(a.out, 'stamp')
    lib, hdr = os.path.join(a.out, 'battle.a'), os.path.join(a.out, 'battle.h')
    if os.path.exists(stamp) and open(stamp).read() == key and os.path.exists(lib) and os.path.exists(hdr):
        print('probe_build: %s up to date' % a.out)
        return
    if os.path.exists(stamp):
        os.remove(stamp)
    # the macros: every one defined after `#include SRC` that the compiler does not predefine
    empty = set(run(cc + ['-dM', '-E', '-x', 'c', os.devnull]).splitlines())
    macros = [m for m in run(cc + ['-dM', '-E', probe]).splitlines() if m not in empty]
    tmp = hdr + '.tmp'
    open(tmp, 'w').write(header(pre, macros))
    obj = os.path.join(a.out, 'battle.o')
    run(cc + ['-c', probe, '-o', obj, '-fkeep-inline-functions', '-fkeep-static-consts'])
    # every file-scope static of the battle, global: a check's reference reaches it
    local = []
    for line in run(['nm', '--defined-only', obj]).splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[1] in 'tdbr' and '.' not in parts[2]:
            local.append(parts[2])
    # one named as a libc function would take the place of libc's in the whole program
    libc = run(cc + ['-print-file-name=libc.so.6']).strip()
    clash = sorted(set(local) & {l.split()[-1].split('@')[0] for l in
                                 run(['nm', '-D', '--defined-only', libc]).splitlines() if l.strip()})
    if clash:
        sys.exit('probe_build: battle statics named as libc symbols: %s' % ' '.join(clash))
    names = os.path.join(a.out, 'globalize.txt')
    open(names, 'w').write('\n'.join(local) + '\n')
    run(['objcopy', '--globalize-symbols=' + names, obj])
    objs = [obj]
    for c in ('core/rt_core.c', 'platform-sw/rt_sw.c'):
        o = os.path.join(a.out, os.path.basename(c)[:-2] + '.o')
        run(cc + ['-c', os.path.join(RUNTIME, c), '-o', o])
        objs.append(o)
    if os.path.exists(lib):
        os.remove(lib)
    run(['ar', 'rcs', lib] + objs)
    os.replace(tmp, hdr)
    open(stamp, 'w').write(key)
    print('probe_build: %s built (%d statics made global)' % (a.out, len(local)))


if __name__ == '__main__':
    main()
