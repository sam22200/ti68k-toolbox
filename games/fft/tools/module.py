#!/usr/bin/env python3
"""The battle engine's modules bank (module.h, campaign/ENGINE.md): a chapter's source built
with FFT_MODULE as a position-independent image.

usage: module.py OUT.bin SOURCE.c COUNT --second OTHER.bin
Module k is SOURCE built with FFT_MODULE = k+1. Active campaign packaging emits
an FMB3 pair: magic, first ID/count/total (u16), shared export token (u32), local
u16 offsets; each FMD2 stores entry/logical size/context offset then the image,
with only the signature retained from the zero-filled context (restored on load).
The token identifies a matching export, not a runtime integrity checksum.
A contiguous balanced partition is deterministic; IDs are fixed within an ABI.
Shards are read in place; the core retains one execution zone (MOD_ZONE).

GCC4TI -mpcrel emits separate sections. The established one_section adapter below
collects them into one .text; relocations/undefined symbols are rejected. No new
assembly kernel is authored here. Omitting --second emits FMB2 only for historical
controls; active runtime rejects it. modules.h records MOD_ZONE/MOD_BANK0_COUNT.
"""
import os
from pathlib import Path
import argparse, itertools
import re
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[3]
T = ROOT / 'tools'
ENV = {'TIGCC': str(T / 'gcc4ti-bin'), 'PATH': '%s:/usr/bin:/bin' % (T / 'gcc4ti-bin/bin')}
# Raw dat payload guard, matching the existing actor/catalogue bank guard.
# Six trailer bytes and the AMS length word still fit the 16-bit variable.
BANK_BUDGET = 65000
CFLAGS = ['-Os', '-Wall', '-W', '-mpcrel', '-mregparm=5', '-fomit-frame-pointer', '-fwhole-program',
          '-I%s' % (T / 'extgraph/lib')]
# A build flag that changes a shared format must reach the images too: the cold
# chapter binding (RESOURCES13) validates the views inside a module, so a core
# built for banded views and modules built for raw ones refuse each other.
CFLAGS += [f for f in os.environ.get('FFT_MODULE_CFLAGS', '').split() if f]


def run(*args, cwd=None):
    p = subprocess.run([str(a) for a in args], env=ENV, cwd=cwd, text=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if p.returncode:
        sys.exit(p.stdout)
    return p.stdout


def one_section(asm):
    out = []
    for line in asm.splitlines():
        s = line.strip()
        if re.search(r'__ref_all_|_tigcc_native', s):    # tigcclib.h's program-format marks
            continue
        m = re.match(r'\.(l?comm)\s+([\w.]+),\s*(\d+)', s)
        if m:
            if m[1] == 'comm':
                out.append('\t.globl %s' % m[2])
            out += ['\t.text', '\t.even', '%s:' % m[2], '\t.skip %s' % m[3]]
        elif s.startswith('.section') or s in ('.data', '.bss'):
            out.append('\t.text')
        else:
            out.append(line)
    return '\n'.join(out) + '\n'


# MOD_SURF'S SETUP CODE AFTER ITS DATA (2026-12-13, campaign/SURFACE_FX.md "RAM"). The base's
# image runs its setup (op 1 with bit 1, then the parts and op 4) from the module zone, then the
# door copies it into its own heap block only up to `surf_cold`: the functions below, moved past
# the statics, cost the battle no heap. No frame path may reach them: a resident line naming a
# label they define fails the build, but the two guarded calls (surface.inc SURF_COLD: the copy
# never re-begins; op 4 is the door's during setup only).
SURF_COLD = ('surf_needs', 'surf_want', 'surf_begin', 'surf_link', 'SURF_FX_PART', 'SURF_FX_SPR', 'surf_costs',
             'surf_pcosts',
             'surf_wides', 'SURF_PICK_CR', 'surf_setup_op')
SURF_COLD_CALLS = {('surf_frame', 'surf_begin'), ('mod_entry', 'surf_begin'), ('mod_entry', 'surf_link'),
                   ('mod_entry', 'surf_setup_op')}   # (surf_frame inlined)


def surf_cold(asm):
    lines = asm.splitlines()
    starts = [i for i, l in enumerate(lines) if re.match(r'[A-Za-z_]\w*:$', l)]
    if not all(n in {lines[i][:-1] for i in starts} for n in SURF_COLD):
        sys.exit('MOD_SURF: a setup function is missing (inlined?): %s' % ', '.join(SURF_COLD))
    blocks, head = [], starts[0] - (lines[starts[0] - 1].strip() == '.even')
    for j, i in enumerate(starts):
        b0 = i - (lines[i - 1].strip() == '.even')
        e = starts[j + 1] if j + 1 < len(starts) else len(lines)
        e -= e < len(lines) and lines[e - 1].strip() == '.even'
        blocks.append((lines[i][:-1], lines[b0:e]))
    cold = [b for b in blocks if b[0] in SURF_COLD]
    hot = [b for b in blocks if b[0] not in SURF_COLD]
    defs = {m for _, bl in cold for l in bl for m in re.findall(r'^([.\w]+):', l)}
    word = re.compile(r'[.\w]+')
    for name, bl in hot:
        for l in bl:
            code = l.split('|')[0]
            for t in word.findall(code):
                if t in defs and (name, t) not in SURF_COLD_CALLS:
                    sys.exit('MOD_SURF: %s reaches the setup code (%s): %s' % (name, t, l.strip()))
    out = lines[:head] + [l for _, bl in hot for l in bl]
    out += ['\t.even', 'surf_cold:'] + [l for _, bl in cold for l in bl]
    return '\n'.join(out) + '\n'


# THE EFFECT IMAGE IS THE ONE BUILT WITH THE LAYER'S FLAGS. Every other image is
# built without them, exactly as before, so no other image changes. They add
# nothing to State, Work, ModCtx or Save, so MOD_SIG is the same on both sides
# and a core still accepts every image it accepted yesterday -- which is checked
# and not assumed: module_shards_valid compares the signature per image.
MOD_FX = int(re.search(r'#define MOD_FX (\d+)',
                       (Path(__file__).resolve().parents[1] / 'fft.h').read_text())[1])
# -DFFT_FX_BANKS BELONGS HERE. `fx_bank_blit` lives in the drawing half since
# 2026-12-02, so without the flag the SHIPPED image has no blitter at all and
# every ripped effect draws nothing -- while every carrier, which passes the
# flag to both halves at once, goes on passing.
PER_MODULE = {MOD_FX: ['-DFFT_COMBAT_FX', '-DFFT_FX_KEEP', '-DFFT_FX_BAKED', '-DFFT_FX_BANKS']}
# The surface effects (campaign/SURFACE_FX.md): their own image, and the DEBUG page's row
# that forces one lives in SCREENS. Neither adds to State, Work or ModCtx.
_FFT_H = (Path(__file__).resolve().parents[1] / 'fft.h').read_text()
MOD_SURF = int(re.search(r'#define MOD_SURF (\d+)', _FFT_H)[1])
MOD_SCREENS = int(re.search(r'#define MOD_SCREENS (\d+)', _FFT_H)[1])
SURFACE_FLAGS = ['-DFFT_SURFACE', '-DFFT_COMBAT_FX']   # (W->fx_sel: a spell holds the layer)
# MOD_SURF is the BASE of a parted layer (tools/surface_parts.py, surface.inc "Base and parts"):
# no effect of its own, every effect and mask past the water cut a part in ffsurf1. A bench that
# names its own set (SURF_SET in FFT_MODULE_CFLAGS) builds the old one-image layer instead.
SURF_BASE_FLAGS = (['-DSURF_PART=0'] + ['-DSURF_SET%d=0UL' % h for h in range(4)]
                   + ['-DSURF_HAS_%s=1' % h for h in ('EDGE', 'NEAR', 'ZPTS', 'ZONE', 'SPOT', 'SHORE', 'FALLS')])
PER_MODULE[MOD_SURF] = SURFACE_FLAGS + ([] if 'SURF_SET' in os.environ.get('FFT_MODULE_CFLAGS', '') else SURF_BASE_FLAGS)
PER_MODULE[MOD_SCREENS] = ['-DFFT_SURFACE']
# The turn order and the map's beats, cold code: smaller by 134 and 130 bytes, under the zone's
# baseline (check_zone.py), 2026-12-27.
MOD_ORDER, MOD_BEATS = (int(re.search(r'#define %s (\d+)' % n, _FFT_H)[1]) for n in ('MOD_ORDER', 'MOD_BEATS'))
PER_MODULE[MOD_ORDER] = PER_MODULE[MOD_BEATS] = ['-fno-tree-loop-optimize']
MOD_CONFIG = int(re.search(r'#define MOD_CONFIG (\d+)', _FFT_H)[1])
PER_MODULE[MOD_CONFIG] = ['-DFFT_SURFACE']   # (the DEBUG page's Surface row, config.inc since 2026-12-14)


def short_branches(source, asm, d):
    """The assembler wraps a `.s` branch over 127 bytes without a word (the snow's `bmi.s`, 2026-12-31: it
    jumped back into data, an Address Error seconds later). The same code with the branches left to its
    own choice must have the same size."""
    size = lambda s, o: (run('m68k-coff-tigcc-as', '-m68000', s, '-o', o),
                         run('m68k-coff-tigcc-objdump', '-h', o).split('.text')[1].split()[0])[1]
    free = d / 'free.s'
    free.write_text(re.sub(r'\bb(ra|sr|hi|ls|cc|cs|ne|eq|vc|vs|pl|mi|ge|lt|gt|le)\.s\b',
                           lambda m: 'jbsr' if m[1] == 'sr' else 'j' + m[1], asm.read_text()))
    if size(asm, d / 'as.o') != size(free, d / 'free.o'):
        sys.exit('%s: a .s branch is over 127 bytes away' % source)


def module(source, k, d):
    src = Path(source).resolve()
    asm, obj, img = d / 'm.s', d / 'm.o', d / 'm.img'
    extra = PER_MODULE.get(k, [])
    run('tigcc', '-S', *CFLAGS, *extra, '-DFFT_MODULE=%d' % (k + 1), '-o', asm, src, cwd=src.parent)
    mask=arithmetic_mask(asm.read_text())
    # Compiler libcalls appear after whole-program elimination. Compile once
    # to discover them, then retain exactly their C forwarding wrappers.
    run('tigcc','-S',*CFLAGS,*extra,'-DFFT_MODULE=%d'%(k+1),
        '-DFFT_MODULE_ARITH_MASK=%d'%mask,'-o',asm,src,cwd=src.parent)
    asm.write_text(one_section(asm.read_text()))
    if k == MOD_SURF and extra is PER_MODULE[MOD_SURF] and '-DSURF_PART=0' in extra:
        asm.write_text(surf_cold(asm.read_text()))
    run('tigcc', '-c', '-o', obj, asm)
    short_branches(source, asm, d)
    heads = run('m68k-coff-tigcc-objdump', '-h', '-r', obj)
    sizes = {n: int(v, 16) for n, v in re.findall(r'^\s*\d+\s+(\S+)\s+([0-9a-f]+)', heads, re.M)}
    if any(v for n, v in sizes.items() if n != '.text') or 'RELOCATION RECORDS' in heads:
        sys.exit('%s: more than one section or relocations\n%s' % (source, heads))
    syms = run('m68k-coff-tigcc-objdump', '-t', obj)
    undefined = re.findall(r'\(sec\s+0\).* (\S+)$', syms, re.M)
    if undefined:
        sys.exit('%s: undefined symbols %s' % (source, ' '.join(undefined)))
    addr = {n: int(v, 16) for v, n in re.findall(r'\(sec\s+1\).* 0x([0-9a-f]+) (\S+)$', syms, re.M)}
    run('m68k-coff-tigcc-objcopy', '-O', 'binary', obj, img)
    image = img.read_bytes()
    if len(image) & 1:
        image += b'\0'
    context_bytes=struct.unpack_from('>H',image,addr['mod_context_size'])[0]
    lay=re.search(r'\| SURF_LAYOUT (.*)',asm.read_text())
    if lay:     # MOD_SURF's base: where check_fx_limits.py reads its block and parts in RAM;
                # 'heap': its heap copy's bytes, up to surf_cold (surface_door.inc)
        import json
        f=dict(re.findall(r'(\w+) #(\d+)',lay[1]))
        out={'image':len(image),'heap':addr.get('surf_cold',len(image)),'surf':addr['surf'],'surf_box':addr['surf_box'],'surf_pk':addr['surf_pk'],'surf_job':addr['surf_job']}
        out.update({k:int(v) for k,v in f.items()})
        text=json.dumps(out,indent=1)+'\n'
        q=src.parent/'data/surface_layout.json'
        if not q.exists() or q.read_text()!=text: q.write_text(text)
    return compact_record(image,addr['mod_entry'],addr['M'],context_bytes)


def arithmetic_mask(assembly):
    helpers=('__divsi3','__udivsi3','__mulsi3')
    text=assembly
    for name in helpers:
        text=re.sub(r'^'+name+r':.*?(?=^\w+:|\Z)','',text,flags=re.M|re.S)
        text=re.sub(r'^\s*\.globl\s+'+name+r'\s*$','',text,flags=re.M)
    return sum(1<<i for i,name in enumerate(helpers)if re.search(r'\b'+name+r'\b',text))


def compact_record(image,entry,context,context_bytes):
    """Omit only the context initialized by the resident, preserving code offsets."""
    assert context_bytes>=2 and context+context_bytes<=len(image)
    assert image[context+2:context+context_bytes]==bytes(context_bytes-2)
    stored=image[:context+2]+image[context+context_bytes:]
    return b'FMD2'+struct.pack('>3H',entry,len(image),context)+stored


def pair_banks(mods):
    """Two contiguous ID ranges, balanced by archived bytes, deterministic tie break."""
    if not 2 <= len(mods) <= 255:
        raise ValueError('split modules require2..255 images')
    def size(part):return 14+sum(len(m)+2 for m in part)
    split=min(range(1,len(mods)),key=lambda i:max(size(mods[:i]),size(mods[i:])))
    token=zlib.crc32(b''.join(mods))
    banks=[]
    for first,part in ((0,mods[:split]),(split,mods[split:])):
        if size(part)>BANK_BUDGET:raise ValueError("module shard exceeds65000-byte production budget")
        bank=bytearray(b'FMB3')+struct.pack('>3HI',first,len(part),len(mods),token)+bytes(2*len(part))
        for i,m in enumerate(part):
            struct.pack_into('>H',bank,14+2*i,len(bank));bank+=m
        if len(bank)>BANK_BUDGET:
            raise ValueError('module shard exceeds65000-byte production budget')
        banks.append(bytes(bank))
    return split,banks


def shard_banks(mods,k):
    """k contiguous shards balanced by archived bytes, the earliest of equal cuts (the
    lexicographic min, as tools/placement.py best_cuts). Five since 2026-12-20: four were
    full to 4 bytes after the Move camera, and every session's next byte would have broken
    them (the user's choice: a fifth archive variable rather than id swaps at no margin)."""
    pre=[0]
    for m in mods:pre.append(pre[-1]+len(m)+2)
    n=len(mods)
    def sizes(c):
        e=(0,)+c+(n,)
        return [14+pre[b]-pre[a] for a,b in zip(e,e[1:])]
    cuts=min(itertools.combinations(range(1,n),k-1),key=lambda c:max(sizes(c)))
    token=zlib.crc32(b''.join(mods));banks=[]
    edges=(0,)+cuts+(n,)
    if max(sizes(cuts))>BANK_BUDGET:raise BankOverflow(cuts,sizes(cuts))
    for first,end in zip(edges,edges[1:]):
        part=mods[first:end]
        bank=bytearray(b'FMB3')+struct.pack('>3HI',first,len(part),n,token)+bytes(2*len(part))
        for i,m in enumerate(part):struct.pack_into('>H',bank,14+2*i,len(bank));bank+=m
        banks.append(bytes(bank))
    return cuts,banks


def quad_banks(mods):
    """Four contiguous shards (the set before 2026-12-20; tools/test_placement.py)."""
    return shard_banks(mods,4)


def triple_banks(mods):
    def size(part):return 14+sum(len(m)+2 for m in part)
    n=len(mods)
    x,y=min(((x,y)for x in range(1,n-1)for y in range(x+1,n)),key=lambda xy:max(size(mods[:xy[0]]),size(mods[xy[0]:xy[1]]),size(mods[xy[1]:])))
    token=zlib.crc32(b''.join(mods));banks=[]
    for first,end in ((0,x),(x,y),(y,n)):
        part=mods[first:end]
        if size(part)>BANK_BUDGET:
            raise BankOverflow((x,y),[size(mods[:x]),size(mods[x:y]),size(mods[y:])])
        bank=bytearray(b'FMB3')+struct.pack('>3HI',first,len(part),n,token)+bytes(2*len(part))
        for i,m in enumerate(part):struct.pack_into('>H',bank,14+2*i,len(bank));bank+=m
        banks.append(bytes(bank))
    return (x,y),banks

def write_changed(path,data):
    if not path.exists() or path.read_bytes()!=data:path.write_bytes(data)


def mod_names():
    """{id: 'MOD_X'}, from fft.h's defines (the ids the images are built with)."""
    skip={'MOD_COUNT','MOD_CORE','MOD_PART'}
    return {int(v):n for n,v in re.findall(r'^#define (MOD_[A-Z_0-9]+) (\d+)\b',_FFT_H,re.M) if n not in skip}


def mod_id(text):
    """An image id given as a number or as its fft.h name (MOD_SURF): the Makefile names them,
    so renumbering an image (tools/placement.py) changes fft.h alone."""
    if text.isdigit():return int(text)
    ids={n:k for k,n in mod_names().items()}
    if text not in ids:sys.exit('module.py: %s is not a module id of fft.h' % text)
    return ids[text]


def write_layout(head,mods,banks,cuts,block,own,zone):
    """data/modules.json: every image's archived record and bank, read by tools/resident_report.py
    and tools/placement.py. Written even when the banks do not fit, so the placement tool can
    propose the renumbering that makes them fit."""
    import json
    names=mod_names()
    edges=[0]+list(cuts)+[len(mods)]
    out={'budget':BANK_BUDGET,'zone':zone,'block':block,'own':own,
         'images':[{'id':k,'name':names.get(k,'?'),'record':len(m),'size':struct.unpack_from('>H',m,6)[0]}
                   for k,m in enumerate(mods)],
         'banks':[{'first':a,'end':b,'bytes':n} for a,b,n in zip(edges,edges[1:],banks)]}
    text=json.dumps(out,indent=1)+'\n'
    path=head.parent/'modules.json'
    if not path.exists() or path.read_text()!=text:path.write_text(text)


class BankOverflow(ValueError):
    """A shard over BANK_BUDGET: its cuts and sizes, for the message and modules.json."""
    def __init__(self,cuts,sizes):
        ValueError.__init__(self,'module shard exceeds65000 bytes; banks %s' % sizes)
        self.cuts,self.sizes=cuts,sizes


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('out',type=Path);ap.add_argument('source');ap.add_argument('count',type=int)
    ap.add_argument('--second',type=Path,help='active FMB3 pair; omit only for historical FMB2 controls')
    ap.add_argument('--third',type=Path,help='third matching FMB3 archive shard')
    ap.add_argument('--fourth',type=Path,help='fourth matching FMB3 archive shard')
    ap.add_argument('--fifth',type=Path,help='fifth matching FMB3 archive shard (the active set)')
    ap.add_argument('--companion',type=mod_id,help='image id or fft.h name kept out of the zone (its own heap block)')
    # Peers share the companion's block, one at a time: the cold Save reader and,
    # since 2026-12-02, the wide monster bodies' renderer (companion.inc).
    ap.add_argument('--companion-peer',help='comma-separated image ids or names sharing the companion block')
    # An image run from a block of its own (MOD_SURF): out of the zone's size, but held to it,
    # since the banks' check lets only the companion past it -- and a battle cannot spare more.
    ap.add_argument('--own',help='comma-separated image ids or names run from their own block, no larger than the zone')
    args=ap.parse_args();out,source,count=args.out,args.source,args.count
    with tempfile.TemporaryDirectory() as d:
        mods = [module(source, k, Path(d)) for k in range(count)]
    peers = [mod_id(x) for x in args.companion_peer.split(',')] if args.companion_peer else []
    block = ([args.companion] if args.companion is not None else []) + peers
    own = [mod_id(x) for x in args.own.split(',')] if args.own else []
    # the core's zone (fft.c): the largest image that runs from it -- never one of
    # the block's, which have their own and may be bigger than the zone.
    zone = max(struct.unpack_from('>H',m,6)[0] for k,m in enumerate(mods) if k not in block + own)
    head = out.parent / 'modules.h'
    try:
        if args.fifth:
            if not args.fourth:ap.error('--fifth requires --fourth')
            splits,banks=shard_banks(mods,5)
            # MOD_BANK_ENDS: every shard's end id, read by fft.c mod_ready's loop
            extra=('#define MOD_BANK0_COUNT %d\n#define MOD_BANK1_END %d\n#define MOD_BANK2_END %d\n'
                   '#define MOD_BANK3_END %d\n#define MOD_BANKS 5\n'%splits+
                   '#define MOD_BANK_ENDS {%s}\n'%','.join(str(x) for x in splits+(len(mods),)))
        elif args.fourth:
            if not args.third:ap.error('--fourth requires --third')
            splits,banks=quad_banks(mods)
            extra=('#define MOD_BANK0_COUNT %d\n#define MOD_BANK1_END %d\n'
                   '#define MOD_BANK2_END %d\n')%splits
        elif args.third:
            if not args.second:ap.error('--third requires --second')
            splits,banks=triple_banks(mods)
            extra='#define MOD_BANK0_COUNT %d\n#define MOD_BANK1_END %d\n'%splits
        elif args.second:
            split,banks=pair_banks(mods);splits=(split,)
            extra='#define MOD_BANK0_COUNT %d\n'%split
        else:
            # Historical control only. Active runtime rejects FMB2.
            bank=bytearray(b'FMB2')+struct.pack('>H',len(mods))+bytes(2*len(mods))
            for i,m in enumerate(mods):struct.pack_into('>H',bank,6+2*i,len(bank));bank+=m
            banks=[bytes(bank)];splits=();extra=''
    except BankOverflow as e:
        # FAIL FAST, AND SAY WHAT TO DO (2026-12-15: 65,284 for 65,000 was fixed by swapping two
        # ids by hand). The banks are contiguous id ranges, so a renumbering is the cure.
        write_layout(head,mods,e.sizes,e.cuts,block,own,zone)
        names=mod_names();edges=[0]+list(e.cuts)+[len(mods)]
        lines=['module banks do not fit (%d bytes each, tools/module.py BANK_BUDGET):'%BANK_BUDGET]
        for i,(a,b,n) in enumerate(zip(edges,edges[1:],e.sizes)):
            lines.append('  bank %d  ids %2d-%-2d  %6d bytes  %s'%(i,a,b-1,n,
                         'OVER by %d'%(n-BANK_BUDGET) if n>BANK_BUDGET else 'margin %d'%(BANK_BUDGET-n)))
        lines.append('the banks are contiguous id ranges: renumber two images (fft.h), as proposed by')
        lines.append('  %s banks %s   (--apply writes fft.h)'%(Path(__file__).parent/'placement.py',head.parent/'modules.json'))
        sys.exit('\n'.join(lines))
    for path,bank in zip((out,args.second,args.third,args.fourth,args.fifth),banks):write_changed(path,bank)
    write_layout(head,mods,[len(b) for b in banks],splits,block,own,zone)
    for k in own:
        size = struct.unpack_from('>H', mods[k], 6)[0]
        if size > zone and not os.environ.get('FFT_OWN_ANY'):   # (a bench's measure only)
            sys.exit('image %d (own block) is %d bytes, above the zone %d: fewer effects in its set' % (k, size, zone))
    head = out.parent / 'modules.h'
    text = '// Generated by tools/module.py: execution zone and archived ID split.\n#define MOD_ZONE %d\n'%zone+extra
    if args.companion is not None:
        size=max(struct.unpack_from('>H',mods[k],6)[0] for k in block)
        limit=int(re.search(r'#define FFT_CORE_COMPANION_MAX (\d+)',(Path(__file__).resolve().parents[1]/'core_limits.h').read_text())[1])
        if size>limit:sys.exit('companion image %d bytes exceeds FFT_CORE_COMPANION_MAX %d (core_limits.h)'%(size,limit))
        text += '#define MOD_COMPANION_BYTES %d\n'%size
    if not head.exists() or head.read_text() != text:
        head.write_text(text)
    print('%s: banks %s bytes (images %s)' % (out.name, '/'.join(str(len(b))for b in banks), ', '.join(str(struct.unpack_from('>H',m,6)[0]) for m in mods)))


if __name__ == '__main__':
    main()
