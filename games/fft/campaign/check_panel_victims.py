#!/usr/bin/env python3
"""Source panel enumeration and frozen weapon hands, PC/sanitizers/actual 68000."""
import argparse,json,re,tempfile
from pathlib import Path
from check import HERE,ROOT,run
from check_flow import data_links

def main():
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--pc-only',action='store_true');ap.add_argument('--native-only',action='store_true');ap.add_argument('--only',choices=('panel_victims','panel_victims_render','panel_victims_capacity'));args=ap.parse_args()
 out=HERE/'x/core-panel-victims/check';out.mkdir(parents=True,exist_ok=True);results={}
 for label,file,program in [('panel_victims','check_panel_victims.c','pvcheck'),('panel_victims_render','check_panel_victims_render.c','pvrender'),('panel_victims_capacity','check_panel_victims_capacity.c','pvcap')]:
  if args.only and args.only!=label:continue
  src=[HERE/file]+([ROOT/'runtime/core/rt_core.c']if label!='mime_geometry'else[]);platform=[ROOT/'runtime/platform-sw/rt_sw.c']if label!='mime_geometry'else[];log=out/(label+'-pc.log')
  if args.native_only:pc=log.read_text()
  else:
   run(['cc','-std=gnu99','-O1','-g','-w','-o',out/program,*src,*platform])
   with tempfile.TemporaryDirectory(prefix='fft-panel_victims-')as folder:
    data=Path(folder);data_links(data);(data/"fpanel.bin").symlink_to(HERE/"x/core-panel-victims/oracle/fpanel.bin");pc=run([out/program],data)
    run(['cc','-std=gnu99','-O1','-g','-w','-fsanitize=address,undefined','-fno-sanitize=shift','-o',out/(program+'-san'),*src,*platform])
    san=run(['env','ASAN_OPTIONS=detect_leaks=0',out/(program+'-san')],data);assert pc==san
   log.write_text(pc)
  print(pc.strip(),flush=True);m=re.search(label+r' (\w+) failures 0 checks (\d+)',pc);assert m,pc
  result=dict(checks=int(m[2]),hash=m[1],sanitizers_equal=True)
  if not args.pc_only:
   run([ROOT/'tools/bin/ti-cc','-DRT_CYCLES','-DFFT_CHECK_NATIVE_ORDINAL','-o',out/program,*src,ROOT/'lib/unpack68k.s',ROOT/'tools/extgraph/lib/tilemap.a'])
   cmd=[ROOT/'tools/bin/ti-cycles','--frames',0,'--arg',61,'--max',20000]
   for bank in 'ffbm ffbn ffbo ffbp ffbq ffgv0 ffgv1 ffgv2 ffgv3 ffga ffgi ffgd ffcp ffcu ffcw ffca ffcb ffcc ffcd ffcj'.split():cmd+=['--file',HERE/'data'/(bank+'.89y')]
   fixture=HERE/'x/core-panel-victims/oracle'
   run([ROOT/'tools/gcc4ti-bin/bin/ttbin2oth','-89','dat','fpanel.bin','fpanel'],fixture)
   cmd+=['--file',fixture/'fpanel.89y']
   native=run([*cmd,out/(program+'.89z')]);(out/(label+'-native.log')).write_text(native)
   values=[int(v,16)for v in re.findall(r'value: .*?\(0x([0-9a-f]+)\)',native)]
   assert values[-3:]==[int(m[1],16),0,int(m[2])] and '_main returned'in native,native[-4000:]
   result['native_equal']=True
   if label=='panel_victims':result['native_layouts']=dict(zip(('Unit','State','Work','Save','ModCtx'),values[-8:-3]))
  results[label]=result
 previous=json.loads((out/'results.json').read_text())if(out/'results.json').exists()else{};previous.update(results)
 (out/'results.json').write_text(json.dumps(previous,indent=2)+'\n');print(previous,flush=True)
if __name__=='__main__':main()
