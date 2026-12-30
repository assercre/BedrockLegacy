"""Only in a disposable, stopped LegacyTest copy. Replaces the test rigs."""
import json, pathlib, re, subprocess, sys
root=pathlib.Path(__file__).resolve().parents[1]
lab=root/'.build/lab'
props=set((lab/'server.properties').read_text(encoding='utf8').splitlines())
if not {'server-ip=127.0.0.1','level-name=LegacyTest','server-name=BedrockLegacy Lab','allow-list=true','enable-lan-visibility=false'}<=props:
    raise RuntimeError('Refusing to modify a non-lab world')
cfg=lab/'mods/BedrockLegacy/config/config.json'
saved=cfg.read_bytes() if cfg.is_file() else None
cfg.parent.mkdir(parents=True,exist_ok=True)
def run(tag,commands):
    subprocess.run([sys.executable,'-X','utf8','tests/lab.py',tag,'@wait-area','@1',*commands],
        cwd=root,check=True,stdout=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW|subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    s=re.sub(r'\x1b\[[0-9;]*m','',(root/'.build'/('session-'+tag+'.log')).read_text(encoding='utf8'))
    assert 'Quit correctly' in s and not any(x in s for x in ('Syntax error','FATAL','hook failed'))
    return s
front="""difficulty normal
time set midnight
gamerule domobspawning false
gamerule doentitydrops false
kill @e[type=!player,x=8,y=100,z=12,r=15]
fill 5 99 10 12 105 14 air
fill 6 99 11 11 99 13 stone
fill 7 99 12 10 103 12 obsidian
fill 8 100 12 9 102 12 air
fill 8 100 11 9 102 11 glass
fill 8 100 13 9 102 13 glass""".splitlines()
rear="""execute in nether run kill @e[type=!player,x=1,y=95,z=1,r=48]
execute in nether run fill -12 85 -12 12 110 12 air
execute in nether run fill -6 94 -6 7 94 8 netherrack
execute in nether run fill 0 94 1 3 98 1 obsidian
execute in nether run fill 1 95 1 2 97 1 air
execute in nether run setblock 1 95 1 fire
@0.6
execute in nether run testforblock 1 95 1 portal""".splitlines()
check=['execute in nether run testforblock 1 95 1 portal']
def verify():
    settings=dict.fromkeys(json.loads((root/'all-on.json').read_text()),False)
    settings.update(diagnostics=True,javaWeakLoading=True)
    cfg.write_text(json.dumps(settings))
    label='tickets'
    def net(cmd):return "execute in nether run "+cmd
    wide=[net("tickingarea remove legacyGate"),net("tickingarea add circle 1 95 1 4 blwkrig true"),"@4"]
    clear=[net("tickingarea remove blwkrig"),"@0.5"]
    build=[]
    read=[]
    for x in (6,18,34,50):
     build+=[net(f'fill {x} 94 6 {x} 98 6 air'),net(f'setblock {x} 94 6 chest'),net(f'setblock {x} 95 6 hopper ["facing_direction"=0]'),net(f'replaceitem block {x} 95 6 slot.container 0 diamond 36')]
     read.extend([net(f'replaceitem block {x} 95 6 slot.container 0 keep gold_ingot 1')])
    s=run(label+"prep",wide+rear+build+clear)
    assert s.count("36 * Diamond")==4
    wave=['setblock 9 100 12 fire','@0.4','summon pig 8.5 100 12.5','@2']
    audit=['tickingarea list all-dimensions',*check[:1],net('testfor @e[type=pig,x=1,y=95,z=1,r=18]')]
    s=run(label,front+check[:1]+wave+audit+['@7','summon pig 8.5 100 12.5','@7']+audit+['@9']+audit)
    print('\n'.join(l[:165] for l in s.splitlines() if 'Weak |' in l and 'block tick' not in l or 'Found Pig' in l or '1,95,1.' in l or 'blwk_' in l))
    assert s.count("Weak | open ")==s.count("Weak | release ")==1
    assert 'Found Pig, Pig' in s and 'radius=1' in s and ' ok=1' in s
    assert s.count("Successfully found the block at 1,95,1.")==2
    s=run(label+"inspect",wide+read+clear)
    print([l for l in s.splitlines() if 'Gold Ingot' in l])
    rows=[l for l in s.splitlines() if 'Gold Ingot' in l]
    assert len(rows)==4 and ['Replaced slot' in l for l in rows]==[True,True,True,False],rows
    print('PASS 3x3 active, outer hopper running, next hopper idle, release')
try:
    verify()
finally:
    if saved is None:cfg.unlink(missing_ok=True)
    else:cfg.write_bytes(saved)
