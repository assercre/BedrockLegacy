"""Regressions for 26.60 in a disposable LegacyTest world. Requires LEGACY_GAME_LAB."""
import json, pathlib, re, subprocess, sys
root=pathlib.Path(__file__).resolve().parents[1]
lab=root/'.build/lab'
commands=[
 "fill 8 199 8 13 199 13 stone",
 "fill 8 200 8 13 203 13 air",
 "setblock 12 199 12 emerald_block",
 "@0.4",
 "gamemode survival @a",
 "tp @a 12 200 12",
 "setblock 9 200 10 campfire [\"extinguished\"=true]",
 "setblock 10 200 10 soul_campfire [\"extinguished\"=true]",
 "setblock 11 200 10 candle",
 "setblock 12 200 10 white_candle",
 "@1",
 "setblock 13 199 12 gold_block",
 "@0.3",
 "testforblock 9 200 10 campfire [\"extinguished\"=false]",
 "testforblock 10 200 10 soul_campfire [\"extinguished\"=false]",
 "testforblock 11 200 10 candle [\"lit\"=true]",
 "testforblock 12 200 10 white_candle [\"lit\"=true]",
 "setblock 13 199 12 stone",
 "setblock 12 199 12 stone",
 "fill 8 200 8 13 203 13 air",
 "setblock 12 199 12 emerald_block",
 "gamemode survival @a",
 "setblock 12 200 10 tnt",
 "setblock 13 199 12 gold_block",
 "@0.2",
 "testfor @e[type=tnt]",
 "testforblock 12 200 10 air",
 "testforblock 12 201 10 air",
 "kill @e[type=tnt]",
 "setblock 13 199 12 stone",
 "setblock 12 199 12 stone",
 "kill @e[x=6,y=219,z=10,r=10]",
 "fill 1 218 7 13 221 13 air",
 "fill 1 218 7 13 218 13 stone",
 "time set midnight",
 "fill 8 199 8 13 199 13 stone",
 "setblock 12 199 12 emerald_block",
 "@0.5",
 "gamemode survival @a",
 "summon pillager 10 219 12 0 0 minecraft:spawn_as_illager_captain",
 "event entity @e[type=pillager,x=10,y=219,z=12,r=4] minecraft:promote_to_patrol_captain",
 "damage @e[type=pillager,x=10,y=219,z=12,r=4] 100 entity_attack entity @a[c=1]",
 "fill 1 218 7 13 221 13 air",
 "fill 1 218 7 13 218 13 stone",
 "summon shulker 6 219 9",
 "summon shulker 6 219 12",
 "setblock 5 219 9 piston [\"facing_direction\"=4]",
 "setblock 4 219 12 piston [\"facing_direction\"=4]",
 "setblock 5 219 12 stone",
 "setblock 4 219 9 redstone_block",
 "setblock 3 219 12 redstone_block",
 "@1.2",
 "testforblock 6 219 9 piston_arm_collision",
 "testforblock 6 219 12 stone",
 "@1",
 "kill @e[x=6,y=219,z=10,r=10]",
 "fill 1 218 7 13 221 13 air",
 "fill 1 218 7 13 218 13 stone",
 "time set midnight",
 "summon zombie 2 219 10 0 0 minecraft:as_baby",
 "summon husk 4 219 10 0 0 minecraft:as_baby",
 "summon drowned 6 219 10 0 0 minecraft:as_baby",
 "summon zombie_villager 8 219 10 0 0 minecraft:as_baby",
 "summon zombie_pigman 10 219 10 0 0 minecraft:as_baby",
 "summon zombie 6 219 13 0 0 minecraft:as_adult",
 "@0.6",
 "kill @e[x=6,y=219,z=10,r=10]",
 "fill 0 229 0 15 233 15 stone",
 "fill 1 230 1 14 232 14 air",
 "fill 1 230 2 14 232 2 stone",
 "setblock 0 230 4 glowstone",
 "fill 1 230 5 14 232 5 stone",
 "setblock 6 230 7 glowstone",
 "fill 1 230 8 14 232 8 stone",
 "setblock 7 230 10 glowstone",
 "fill 1 230 11 14 232 11 stone",
 "@0.5",
 "summon zombie 14 230 1",
 "summon zombie 14 230 4",
 "summon zombie 14 230 7",
 "summon zombie 14 230 10",
 "setblock 13 199 12 diamond_block",
 "@0.4",
 "kill @e[x=9,y=230,z=7,r=10]",
 "setblock 13 199 12 stone",
 "fill 0 236 0 14 241 15 air",
 "fill 0 236 0 14 236 15 stone",
 "setblock 6 237 2 stone",
 "setblock 7 237 2 redstone_lamp",
 "setblock 5 237 2 unpowered_repeater [\"minecraft:cardinal_direction\"=\"west\"]",
 "setblock 4 237 2 redstone_block",
 "setblock 6 237 5 glass",
 "setblock 7 237 5 redstone_lamp",
 "setblock 5 237 5 unpowered_repeater [\"minecraft:cardinal_direction\"=\"west\"]",
 "setblock 4 237 5 redstone_block",
 "setblock 6 237 8 beacon",
 "setblock 7 237 8 redstone_lamp",
 "setblock 5 237 8 unpowered_repeater [\"minecraft:cardinal_direction\"=\"west\"]",
 "setblock 4 237 8 redstone_block",
 "setblock 6 237 11 sea_lantern",
 "setblock 7 237 11 redstone_lamp",
 "setblock 5 237 11 unpowered_repeater [\"minecraft:cardinal_direction\"=\"west\"]",
 "setblock 4 237 11 redstone_block",
 "@0.6",
 "testforblock 7 237 2 lit_redstone_lamp",
 "testforblock 7 237 5 lit_redstone_lamp",
 "testforblock 7 237 8 lit_redstone_lamp",
 "testforblock 7 237 11 lit_redstone_lamp",
 "fill 1 219 7 13 221 13 air",
 "setblock 4 219 9 dispenser [\"facing_direction\"=5]",
 "replaceitem block 4 219 9 slot.container 0 arrow 1 26",
 "summon shulker 6 219 9",
 "setblock 4 220 9 redstone_block",
 "@0.55",
 "testfor @e[type=arrow,x=5,y=219,z=9,r=5]",
 "@0.5",
 "kill @e[x=6,y=219,z=10,r=10]",
 "fill 1 218 7 13 221 13 air",
 "fill 1 218 7 13 218 13 stone",
 "setblock 3 220 8 dispenser",
 "setblock 8 220 8 dropper",
 "replaceitem block 3 220 8 slot.container 0 stone 32",
 "replaceitem block 8 220 8 slot.container 0 stone 32",
 "setblock 12 219 12 gold_block",
 "@3.6",
 "setblock 12 219 12 air"
]
def verify(s,on):
    assert 'Quit correctly' in s and 'Syntax error:' not in s and 'FATAL' not in s
    assert f'T5 RULE minecraft:river drowned ' in s
    for name in ['river','frozen_river','ocean']:
        herd='2..4' if on or name=='ocean' else '1..1'
        assert any(f'T5 RULE minecraft:{name} drowned ' in line and f'herd={herd}' in line for line in s.splitlines()),name
    for b in (0,1,7,8):
        count=128 if b==0 or (on and b<=7) else 0
        assert f'sky=0 block={b} accept={count} dark={count}' in s,('light',b)
    for mob in ['zombie','zombie_villager_v2','husk','zombie_pigman','drowned']:
        dims=re.findall(r'T5 ACT minecraft:'+mob+r' [^ ]+ hp=20 baby=1 size=([\d.]+),([\d.]+)',s)
        assert any(abs(float(w)-(.30 if on else .49))<.001 and abs(float(h)-(.95 if on else .98))<.001 for w,h in dims),mob
    for b in ['gravel','carrots','potatoes','glowstone','stone']:
        assert f'T5 BONUS minecraft:{b} {3 if on and b!="stone" else 0}' in s,b
    for b in ['campfire','soul_campfire','candle','white_candle','tnt']:
        assert f'T5 USE minecraft:{b} ok={int(on)} slot=minecraft:enchanted_book' in s,b
    assert ('Found Block of TNT' in s)==on
    if on:assert s.count('Successfully found the block at 12,200,10.')>=2
    assert 'Successfully found the block at 12,201,10.' in s
    assert ('R1 | captain bottle replaced, ticks=120000' in s)==on
    assert ('Ominous Bottle' in s)!=on
    for z in [2,5,8,11]:
        assert (f'Successfully found the block at 7,237,{z}.' in s)==(z==2 or (on and z!=5)),z
    if on:
        for z in [9,12]:
            hp=re.findall(r'T5 ACT minecraft:shulker 6,219,'+str(z)+r' hp=(\d+)',s.split('T5 LIGHT')[0])
            assert any(0<int(h)<30 for h in hp),('D1',z)
        assert "F13 | closed shell, removed=0" in s and re.search(r"poison=[1-9]",s)
    assert re.search(r"poison=[1-9]",s), "The arrow must hit the target"
    assert ('F13 | closed shell' in s)==on
    assert ('Found Arrow' in s)==on
    series=[(int(t),int(a),int(b)) for t,a,b in re.findall(r'T5 F12 (\d+) input=\d (\d+)/\d (\d+)/\d',s)]
    assert len(series)==65 and all(a==b for t,a,b in series)
    assert series[0][1]==32 and series[35][1]==27 and series[-1][1]==24,series
    print('PASS', 'enabled' if on else 'disabled', 'F12 decrements',[t for t,a,b in series[1:] if series[t-1][1]>a])
def run(on):
    props=(lab/'server.properties').read_text(encoding='utf-8-sig').splitlines()
    assert all(n in props for n in ('level-name=LegacyTest','server-ip=127.0.0.1','enable-lan-visibility=false'))
    assert b'T5 LIGHT' in (root/'.out/server/BedrockLegacy.dll').read_bytes()
    cfg=lab/'mods/BedrockLegacy/config/config.json'
    saved=cfg.read_bytes()
    name='legacy5-on' if on else 'legacy5-off'
    batch=list(commands)
    if on:batch[batch.index("testforblock 6 219 12 stone")+1]="@7"
    try:
        values=dict.fromkeys(json.loads((root/'all-on.json').read_text()),on)
        values['diagnostics']=True
        cfg.write_text(json.dumps(values))
        subprocess.run([sys.executable,'-X','utf8',str(root/'tests/lab.py'),name,'@wait-area','@0.7',*batch],check=True,cwd=root)
    finally:
        cfg.write_bytes(saved)
    verify((root/'.build'/('session-'+name+'.log')).read_text(encoding="utf8"),on)
if __name__=='__main__':
    for on in (False,True):run(on)
