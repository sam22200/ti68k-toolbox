#!/usr/bin/env python3
"""ffload, what fftstory (campaign/launcher.c) runs from its stack: two position-independent images.

usage: loading.py OUT.bin

- at 0, campaign/loading.c, the picture between two programs: u32 'FFLD', then five `bra.w`
  (interrupt, start, finish, leave, enter), then the code with its statics. A program fftstory
  launches finds it from the auto-int 1 vector, which is the first branch, by the magic before it
  (rt_ti.c RT_LOADING).
- at IMAGE, campaign/pack_check.c, the package checks: one `bra.w`, then the code.
Each fits the launcher's buffer, IMAGE bytes.
"""
import re
import struct
import sys
import tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import module as M

IMAGE = 1600                            # launcher.c's IMAGE_BYTES
CAMPAIGN = Path(__file__).resolve().parents[1] / 'campaign'


def image(name, entries, magic=b''):
    flags = [f for f in M.CFLAGS if f != '-fwhole-program']
    with tempfile.TemporaryDirectory() as t:
        asm, obj, img = (Path(t) / n for n in ('l.s', 'l.o', 'l.img'))
        M.run('tigcc', '-S', *flags, '-o', asm, CAMPAIGN / name, cwd=CAMPAIGN)
        asm.write_text(M.one_section(asm.read_text()))
        M.run('tigcc', '-c', '-o', obj, asm)
        heads = M.run('m68k-coff-tigcc-objdump', '-h', '-r', obj)
        syms = M.run('m68k-coff-tigcc-objdump', '-t', obj)
        undefined = re.findall(r'\(sec\s+0\).* (\S+)$', syms, re.M)
        if 'RELOCATION RECORDS' in heads or undefined:
            sys.exit('%s: relocations or undefined symbols %s\n%s' % (name, ' '.join(undefined), heads))
        at = {n: int(v, 16) for v, n in re.findall(r'\(sec\s+1\).* 0x([0-9a-f]+) (\S+)$', syms, re.M)}
        M.run('m68k-coff-tigcc-objcopy', '-O', 'binary', obj, img)
        code = img.read_bytes()
    head = 4 * len(entries)
    out = magic + b''.join(struct.pack('>Hh', 0x6000, head - 4 * i - 2 + at[n]) for i, n in enumerate(entries)) + code
    if len(out) > IMAGE:
        sys.exit('%s: %d bytes, the launcher keeps %d' % (name, len(out), IMAGE))
    print('ffload: %s %d of %d bytes' % (name, len(out), IMAGE))
    return out + bytes(IMAGE - len(out))


if __name__ == '__main__':
    Path(sys.argv[1]).write_bytes(image('loading.c', ('interrupt', 'start', 'finish', 'leave', 'enter'), b'FFLD')
                                  + image('pack_check.c', ('pack_check',)))
