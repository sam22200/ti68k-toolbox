#!/usr/bin/env python3
"""Boot the unchanged tactical rules with real installed and remapped pack data.

The three programs compile at once (the PC two at -O0: they only boot the battle) and the
seven installed cases run at once, each in its own folder (81 s serial before)."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
import json
from pathlib import Path
import re
import sys
import tempfile

from check_chapter_packages import run, HERE, ROOT
sys.path.insert(0, str(HERE.parent/'tools'))
import chapter_packages as packages
import guest_bank


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--input',type=Path,required=True)
    ap.add_argument('--out',type=Path,default=HERE/'x/chapter-packages/routing')
    args=ap.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
    source=packages.read_group(args.input)
    core=json.loads((HERE/'packages/core.json').read_text())
    chapter=json.loads((HERE/'packages/chapter-01.json').read_text())
    # the routing mechanism on Chapter I as hand-wired (Orbonne 1, Gariland 2): the cases below
    # remap to band 3 and expect 4 absent; the Studio's shipped routes (packages/shipped.json,
    # studio/ship.py) take bands from 3 up and are played by its own trial
    mine=json.loads((HERE/'packages/shipped.json').read_text())['maps']
    gone={e['prefix'] for e in mine}|{'y','4','x','5','6','7','8','9','2','3','0','w'} # (Mandalia, Sweegy Woods, Dorter, the Windmill, the cellar, the fort, Lenalia and Fort Zeakden, played by ram-check; the last fields, by check_road_battle.py)
    chapter['routes']=[r for r in chapter['routes'] if r['prefix'] not in gone]
    theirs=lambda n:len(n)>2 and n[2] in gone and re.fullmatch('ff.(v[0-3]|a|i|d|st)',n)
    # (the guests and the objectives of the routes left out go with them)
    chapter['persistent_guests']=[g for g in chapter['persistent_guests'] if g['route'] not in gone]
    chapter['steps']=[s for s in chapter['steps'] if s['argument'] not in (1000,1200,1400,1600,1700,1800,2000,2200)]
    chapter['variables']=[n for n in chapter['variables'] if not theirs(n) and n!='ffgo']
    source={n:v for n,v in source.items() if not theirs(n) and n!='ffgo'}
    source['ffgu']=packages.Variable('ffgu',0x1c,3,guest_bank.build(chapter['persistent_guests'])+packages.resources.TRAILER)
    src=HERE/'check_package_routing.c';rt=ROOT/'runtime/core/rt_core.c'
    builds=[(['cc','-std=gnu99','-O0','-g','-w','-o',out/'pc',src,rt,ROOT/'runtime/platform-sw/rt_sw.c'],out/'pc-build.log'),
            (['cc','-std=gnu99','-O0','-g','-w','-fsanitize=address,undefined','-fno-pie','-no-pie',
              '-o',out/'san',src,rt,ROOT/'runtime/platform-sw/rt_sw.c'],out/'san-build.log'),
            ([ROOT/'tools/bin/ti-cc','-DRT_CYCLES','-o',out/'pkroute',src,rt,
              ROOT/'lib/unpack68k.s',ROOT/'tools/extgraph/lib/tilemap.a'],out/'native-build.log')]
    with ThreadPoolExecutor(len(builds)) as pool:
        list(pool.map(lambda b:run(b[0],ROOT,b[1]),builds))
    def case(job):
        label,scenario,remap=job
        spec=deepcopy(chapter)
        case_source=source
        if label=='shared-arena':
            from check_chapter_resources import expanded_fixture
            case_source,spec=expanded_fixture(source,spec)
        if remap:
            spec['routes'][1]['band']=3
            for step in spec['steps']:
                if step['program']!='scene' and step['argument']==200:step['argument']=300
        if label=='continuation-only':
            spec.update(id=2,requires_flag=1,previous=1,routes=[{'band':3,'prefix':'g'}])
            spec['steps']=[s for s in spec['steps'] if s.get('skip_flag')!=1]
            spec['variables']=[n for n in spec['variables'] if not n.startswith('ffo') and n not in ('ffs0','ffsq','ffs9')]
        with tempfile.TemporaryDirectory(prefix='fft-installed-pack-')as folder:
            data=Path(folder)
            _,shared,packs=packages.build(case_source,core,[spec],data/'delivery',allow_unused=label=='continuation-only')
            variables=shared+packs[0][1]
            if label=='missing-pack':variables=[v for v in variables if v.name!='ffpack']
            for v in variables:
                # PC rt_file opens raw data, while native reads AMS's dat trailer.
                if v.kind==0x1c and v.payload.endswith(b'\0dat\0\xf8'):(data/(v.name+'.bin')).write_bytes(v.raw)
                (data/(v.name+('.89z' if v.kind==0x21 else '.89y'))).write_bytes(packages.group_bytes([v],single=True))
            san=run([out/'san',scenario],data,out/(label+'-san.log'))
            pc=run([out/'pc',scenario],data,out/(label+'-pc.log'))
            m=re.search(r'routing ([0-9A-F]+) failures 0 checks (\d+)',pc)
            assert m and re.search(r'routing ([0-9A-F]+) failures 0 checks (\d+)',san).groups()==m.groups(),(pc,san)
            cmd=[ROOT/'tools/bin/ti-cycles','--frames',0,'--arg',scenario,'--max',10000]
            for v in variables:
                cmd+=['--file',data/(v.name+('.89z' if v.kind==0x21 else '.89y'))]
            native=run([*cmd,out/'pkroute.89z'],ROOT,out/(label+'-native.log'))
            values=[int(v,16)for v in re.findall(r'value: .*?\(0x([0-9a-f]+)\)',native)]
            assert values[-3:]==[int(m[1],16),0,int(m[2])],(label,pc,values)
        return dict(case=label,checks=int(m[2]),hash=m[1],native_equal=True),label+': '+pc.strip()
    cases=[('orbonne',101,False),('gariland',201,False), ('remapped-gariland',301,True),('continuation-only',301,True), ('shared-arena',301,False), ('absent-route',401,True),('missing-pack',299,False)]
    with ThreadPoolExecutor(len(cases)) as pool:
        results=list(pool.map(case,cases))
    report=[r for r,_ in results]
    for _,line in results:print(line,flush=True)
    (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':main()
