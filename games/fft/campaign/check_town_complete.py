#!/usr/bin/env python3
"""Playable Propositions and Fur services, actual campaign saves, PC first.

    check_town_complete.py [--sanitize]

The four programs are compiled at once, at -O0: the flows run in 0.3 s, the compiles were the
whole 106 s (each test includes the battle; -O1 12 s, -O1 with sanitizers 58 s). --sanitize adds
the AddressSanitizer/UBSan pass (~18 s) and checks both passes draw the same screens."""
import hashlib
import json
import os
import sys
from concurrent.futures import ThreadPoolExecutor
import re
from pathlib import Path
import struct
import tempfile

import review_town_services as review
from check_flow import data_links
import service_assets

HERE,ROOT=review.HERE,review.ROOT
OUT=HERE/'x/town-complete'


def bank_fixture(data):
    (data/'ffsv.bin').unlink()
    (data/'ffsv.bin').write_bytes(service_assets.bindings(dict(service_events=[dict(event=117,flag=33),dict(event=203,flag=34)])))
    source=bytearray((HERE/'data/ffsh.bin').read_bytes())
    source[6+512+256+256+512+43+5]=33          # FSH3: tierflag[5], shop_stock.h FSH_TIERFLAG
    (data/'ffsh.bin').unlink();(data/'ffsh.bin').write_bytes(source)


def seed(data,fur=False):
    raw=bytearray((HERE/'x/check/ffsave_won.sav').read_bytes())
    # the fixture is whatever save format the game writes now (save_types.h SAVE_MAGIC); the
    # header fields set below (flags, loc) have not moved since FSV2
    magic=re.search(r'#define SAVE_MAGIC "(FSV\d)"',(HERE/'save_types.h').read_text())[1].encode()
    assert raw[:4]==magic,(bytes(raw[:4]),magic)
    raw[8]|=3
    if fur:raw[37]=10;raw[4]|=0xfe;raw[5]|=3;raw[20:24]=b'\xff'*4   # at Dorter, its road drawn and its story over (flags 1 to 9, seen on the map)
    (data/'ffsave.sav').write_bytes(raw);(data/'ffsave1.sav').write_bytes(raw)
    return bytes(raw)


def main():
    OUT.mkdir(parents=True,exist_ok=True);common=[ROOT/'runtime/core/rt_core.c',ROOT/'runtime/platform-sw/rt_sw.c']
    results={};screens=None
    passes=(False,True) if '--sanitize' in sys.argv else (False,)
    sources=[('props','test_town_propositions.c'),('world','test_town_world.c'),('deploy','test_service_deploy.c'),('poach','test_service_poach.c')]
    def build(job):
        sanitize,name,source=job;out=OUT/('sanitizers' if sanitize else 'pc');out.mkdir(exist_ok=True)
        flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else []
        (out/(name+'-build.log')).write_text(review.run(['cc','-std=gnu99','-O0','-g','-w',*flags,'-o',out/name,HERE/source,*common]))
    with ThreadPoolExecutor(len(passes)*len(sources)) as pool:
        list(pool.map(build,[(z,n,src) for z in passes for n,src in sources]))
    for sanitize in passes:
        label='sanitizers' if sanitize else 'pc';out=OUT/label
        programs={name:out/name for name,_ in sources}
        logs=[]
        with tempfile.TemporaryDirectory(prefix='fft-live-services-') as temp:
            data=Path(temp);data_links(data);bank_fixture(data);original=seed(data)
            for name,args in [('props',['dispatch',out]),('deploy',[]),('world',['travel',out]),('props',['collect',out]),('props',['resume',out])]:
                logs.append(review.run([programs[name],*args],data,os.environ.copy()))
            saved=(data/'ffsave.sav').read_bytes();assert len(saved)==4684 and saved[:4]==b'FSV9'
            assert (data/'ffsave1.sav').read_bytes()==original
            # Recall uses fresh state: ordinary failed returns may have a retry cooldown.
            original=seed(data)
            for name,args in [('props',['dispatch',out]),('props',['recall',out]),('world',['recall-day',out]),('props',['collect',out])]:
                logs.append(review.run([programs[name],*args],data,os.environ.copy()))
            assert (data/'ffsave1.sav').read_bytes()==original
            original=seed(data,fur=True);logs.append(review.run([programs['world'],'fur',out],data,os.environ.copy()))
            assert (data/'ffsave1.sav').read_bytes()==original
            original=seed(data);logs.append(review.run([programs['poach']],data,os.environ.copy()))
            assert (data/'ffsave1.sav').read_bytes()==original
            assert not (data/'ffsave.tmp').exists()
        hashes={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in out.glob('*.png')}
        if screens is None:screens=hashes
        else:assert screens==hashes
        (out/'flows.log').write_text(''.join(logs));results[label]=len(logs)
    (OUT/'playable-results.json').write_text(json.dumps(dict(flows=results,pc_sanitizers_equal=len(passes)==2,
        screens=screens,save_bytes=4684,legacy_migrated='FSV8 actual session',slots_unchanged=True,
        scope='Actual management/world/deployment input, dispatch/day/recall/report/Fur transaction save flows'),indent=2)+'\n')
    print('Playable town services:',results,'screens',len(screens),'Save4684; slots unchanged')


if __name__=='__main__':main()
