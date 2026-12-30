"""Destructive only inside a disposable, stopped, loopback LegacyTest copy.
Require a throwaway workspace and a fresh lab. Run with python tests/roof.py.
"""
import json,pathlib,re,subprocess,sys
root=pathlib.Path(__file__).resolve().parents[1]
lab=root/'.build/lab'
props=set((lab/'server.properties').read_text(encoding='utf-8-sig').splitlines())
assert {'server-ip=127.0.0.1','level-name=LegacyTest','server-name=BedrockLegacy Lab','allow-list=true','enable-lan-visibility=false'}<=props
cfg=lab/'mods/BedrockLegacy/config/config.json'
saved=cfg.read_bytes() if cfg.is_file() else None
def stage(name,on,*cmds):
 settings=dict.fromkeys(json.loads((root/'all-on.json').read_text()),False)
 assert 'netherRoof' in settings
 settings.update(diagnostics=True,netherRoof=on)
 cfg.parent.mkdir(parents=True,exist_ok=True)
 cfg.write_text(json.dumps(settings))
 subprocess.run([sys.executable,'-X','utf8','tests/lab.py','roof-'+name,'@wait-area','@3',*cmds],cwd=root,check=True,
                stdout=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW|subprocess.BELOW_NORMAL_PRIORITY_CLASS)
 log=(root/'.build'/('session-roof-'+name+'.log')).read_text(encoding='utf8')
 assert 'Quit correctly' in log and 'Syntax error' not in log and 'hook failed' not in log,name
 return log
def nether(cmd):return 'execute in nether run '+cmd
def edge(on):
 top=(127,128,144,255,256,318,319,320)
 p=4 if on else 7
 arr=[nether(f'setblock {p} {y} 4 gold_block') for y in top]+['@0.5']
 arr+=[nether(f'testforblock {p} {y} 4 gold_block') for y in top]
 arr+=[f'setblock {p} 319 5 diamond_block',f'testforblock {p} 319 5 diamond_block',f'setblock {p} 320 5 gold_block']
 s=stage('edge-on' if on else 'edge-off',on,*arr)
 assert s.count("The block couldn't be placed")==2+(0 if on else 6)
 assert f'Successfully found the block at {p},319,5.' in s
 for y in top:
  assert (f'Successfully found the block at {p},{y},4.' in s)==(y<(320 if on else 128)),y
coords=[(1024,1024),(-1024,-1024)]
def fills(first):
 cmds=[]
 for x,z in coords:
  for y in [128,160,192,224,256,288]:
   a,b=('gold_block','air') if first else ('iron_block','gold_block')
   cmds.append(nether(f'fill {x-8} {y} {z-8} {x+7} {y+31} {z+7} {a} replace {b}'))
 return cmds
try:
 edge(False)
 edge(True)
 cmds=[nether(f'tickingarea add circle {x} 99 {z} 2 roof{i} true') for i,(x,z) in enumerate(coords)]+['@7']
 for x,z in coords:
  cmds+=[nether(f'testforblock {x} 127 {z} bedrock')]
 s=stage('fill',True,*cmds,*fills(True),'@1')
 assert s.count('8192 blocks filled')==12
 for x,z in coords:assert f'Successfully found the block at {x},127,{z}.' in s
 s=stage('read',True,'@5',*fills(False),'@1',*[nether(f'tickingarea remove roof{i}') for i in range(2)])
 assert s.count('8192 blocks filled')==12
 print('PASS Nether roof heights, lower dimension guard and 98304 persisted blocks')
finally:
 if saved is not None:cfg.write_bytes(saved)
 elif cfg.exists():cfg.unlink()
