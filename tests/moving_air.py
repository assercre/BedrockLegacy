"""Headless console regression on the dedicated LegacyTest world only (Windows BDS).
Keep the area around 0 180 8 ticking. This script rebuilds test rigs there.
The lab must be stopped before running. Build the release server DLL first.
"""
from pathlib import Path
import json
import re
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
lab=root/".build/lab"
props=dict(line.split("=",1) for line in (lab/"server.properties").read_text().splitlines()
           if "=" in line and not line.startswith("#"))
if not (props.get("server-ip")=="127.0.0.1" and props.get("level-name")=="LegacyTest" and
        props.get("allow-list")=="true" and props.get("server-name")=="BedrockLegacy Lab"):
    raise RuntimeError("Use an isolated LegacyTest lab on loopback")
config=lab/"mods/BedrockLegacy/config/config.json"
config.parent.mkdir(parents=True,exist_ok=True)
dll=root/".out/server/BedrockLegacy.dll"
if not dll.is_file() or b"LegacyLab" in dll.read_bytes():
    raise RuntimeError("Build a release DLL first")
saved=config.read_bytes() if config.exists() else None
on=json.loads((root/"all-on.json").read_text())
on["diagnostics"]=True
on["detachedBlock"]=False  # Regression checks below require physical sample removal to stop the rig.
on["pistonRecovery"]=False
new={"infiniteBlock","airBedrock","shulkerNesting","portalBlock","instantDeath","endPortalLava","hostileScaling","zeroLooting","projectilePortal","entityPortal","riderPortal","riderGateway","witherBreak","witherHits","oakDirt","jungleBranch","mangroveRoot","R1","D1","F13","S3","S2","S7","D3a","D4","D5","endPortalSand","pickleBedrock","magicWater","gatewayBlocks","immortalMob","detachedBlock","pistonRecovery","javaWeakLoading","netherRoof"}
old={k:v for k,v in on.items() if k not in new}
old.update(S1=False,custom=44)
def run(name,options,commands):
    config.write_text(json.dumps(options))
    session="checked-"+name
    # Server-started can precede ticking-area load by several seconds.
    result=subprocess.run([sys.executable,"-X","utf8",str(root/"tests/lab.py"),session,"@wait-area","@1.5",*commands],
        cwd=root,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
        creationflags=subprocess.CREATE_NO_WINDOW|subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    path=root/(".build/session-"+session+".log")
    s=re.sub(r"\x1b\[[0-9;]*m","",path.read_text(encoding="utf8"))
    print(name,result.returncode,path,flush=True)
    assert result.returncode==0 and "Quit correctly" in s
    assert "LegacyLab" not in s and "hook failed" not in s
    assert "Successfully found the block at 0,215,10." in s
    lines=s.rsplit("Successfully found the block at 0,215,10.",1)[1]
    assert lines.count("Successfully found the block at")==sum(c.startswith("testforblock ") for c in commands)
    for line in lines.splitlines():
        if " ERR " in line:
            assert any(k in line for k in ("No targets matched selector","0 blocks filled",
                        "Could not replace none slot 0 with")),line
    return s

active="""kill @e[type=item,x=0,y=181,z=6,r=5]
fill -1 179 5 5 183 8 air
setblock 0 180 6 piston ["facing_direction"=4]
setblock 1 180 6 slime
setblock 1 181 6 glass
setblock 2 179 6 dirt
setblock 2 180 6 tall_grass
fill 3 179 5 3 183 8 obsidian
fill 3 180 6 3 182 7 air
setblock 3 180 6 fire
setblock 0 181 5 glass
setblock 0 181 7 glass
setblock -1 181 6 glass
@0.35
testforblock 3 180 6 portal
setblock -1 180 6 redstone_block
@0.6
testforblock 2 180 6 slime
testforblock 2 181 6 glass
testforblock 3 180 6 air
testfor @e[type=item,x=0,y=181,z=6,r=4]
fill -1 179 9 5 183 11 air
setblock 0 180 10 piston ["facing_direction"=4]
setblock 1 180 10 slime
setblock 1 181 10 stone
setblock 2 179 10 dirt
setblock 2 180 10 wooden_door
setblock 3 180 10 bedrock
setblock 4 180 10 bedrock
setblock -1 180 10 redstone_block
@0.6
testforblock 2 180 10 slime
testforblock 2 181 10 stone
testforblock 3 180 10 air
testforblock 4 180 10 bedrock
fill -1 179 13 5 183 15 air
setblock 0 180 14 piston ["facing_direction"=4]
setblock 1 180 14 slime
setblock 1 181 14 glass
setblock 2 179 14 dirt
setblock 2 180 14 sunflower
setblock -1 180 14 redstone_block
@0.6
testforblock 2 180 14 slime
testforblock 2 181 14 glass
testforblock 3 180 14 glass
setblock 3 180 14 air
@0.35
testforblock 3 180 14 glass
fill -1 184 9 5 188 11 air
setblock 0 185 10 piston ["facing_direction"=4]
setblock 1 185 10 slime
setblock 1 186 10 glass
setblock 2 184 10 dirt
setblock 3 185 10 bedrock
setblock -1 185 10 redstone_block
@0.6
testforblock 2 185 10 slime
testforblock 2 186 10 glass
testforblock 3 185 10 bedrock
fill -2 188 9 6 193 11 air
setblock 0 190 10 piston ["facing_direction"=4]
setblock 1 190 10 piston ["facing_direction"=1]
setblock 1 191 10 slime
fill 2 191 10 3 191 10 bedrock
setblock -1 190 10 redstone_block
@0.6
testforblock 2 191 10 slime
testforblock 3 191 10 bedrock
fill 7 177 9 12 184 14 air
kill @e[type=item,x=9,y=181,z=12,r=4]
fill 8 179 11 10 183 13 glass
fill 9 179 12 9 183 12 air
setblock 9 180 12 purple_shulker_box
setblock 9 181 12 stone
setblock 9 182 12 red_shulker_box
replaceitem block 9 182 12 slot.container 0 diamond 1
setblock 9 182 12 air destroy
@0.3
setblock 9 181 12 hopper ["facing_direction"=0]
@1.2
replaceitem block 9 180 12 slot.container 0 keep gold_ingot 1
setblock 9 181 12 air
setblock 9 178 12 blue_shulker_box
setblock 9 179 12 stone
setblock 9 180 12 air destroy
@0.3
setblock 9 179 12 hopper ["facing_direction"=0]
@0.6
@1.2
replaceitem block 9 178 12 slot.container 0 keep emerald 1
replaceitem block 9 179 12 slot.container 0 keep iron_ingot 1""".splitlines()

restart="""@0.4
testforblock 3 180 14 glass
setblock 3 180 14 air
@0.4
testforblock 3 180 14 glass
setblock 3 180 14 iron_block
@0.6
testforblock 3 180 14 iron_block
setblock 3 180 14 air
@0.3
testforblock 3 180 14 glass
setblock 2 181 14 air
setblock 3 180 14 air
@0.4
testforblock 3 180 14 air""".splitlines()

disabled="""kill @e[type=item,x=0,y=181,z=6,r=5]
fill -1 179 5 5 183 8 air
setblock 0 180 6 piston ["facing_direction"=4]
setblock 1 180 6 slime
setblock 1 181 6 glass
setblock 2 179 6 dirt
setblock 2 180 6 tall_grass
fill 3 179 5 3 183 8 obsidian
fill 3 180 6 3 182 7 air
setblock 3 180 6 fire
setblock 0 181 5 glass
setblock 0 181 7 glass
setblock -1 181 6 glass
@0.35
testforblock 3 180 6 portal
setblock -1 180 6 redstone_block
@0.6
testforblock 2 180 6 slime
testforblock 2 181 6 glass
testforblock 3 180 6 portal
fill -1 179 9 5 183 11 air
setblock 0 180 10 piston ["facing_direction"=4]
setblock 1 180 10 slime
setblock 1 181 10 stone
setblock 2 179 10 dirt
setblock 2 180 10 wooden_door
setblock 3 180 10 bedrock
setblock 4 180 10 bedrock
setblock -1 180 10 redstone_block
@0.6
testforblock 2 180 10 slime
testforblock 2 181 10 stone
testforblock 3 180 10 bedrock
testforblock 4 180 10 bedrock
fill -1 179 13 5 183 15 air
setblock 0 180 14 piston ["facing_direction"=4]
setblock 1 180 14 slime
setblock 1 181 14 glass
setblock 2 179 14 dirt
setblock 2 180 14 sunflower
setblock -1 180 14 redstone_block
@0.6
testforblock 2 180 14 slime
testforblock 2 181 14 glass
testforblock 3 180 14 air
@0.35
testforblock 3 180 14 air
fill 8 179 11 11 185 14 air
setblock 9 180 12 purple_shulker_box
setblock 9 181 12 hopper ["facing_direction"=0]
replaceitem block 9 181 12 slot.container 0 red_shulker_box 1
@1
replaceitem block 9 180 12 slot.container 0 keep diamond 1
replaceitem block 9 181 12 slot.container 0 keep emerald 1
@0.3""".splitlines()
oak_stroke="""fill -1 179 13 5 183 15 air
setblock 0 180 14 piston ["facing_direction"=4]
setblock 1 180 14 slime
setblock 1 181 14 oak_log ["pillar_axis"="x"]
setblock 2 179 14 dirt
setblock 2 180 14 sunflower
setblock -1 180 14 redstone_block
@0.6
testforblock 2 180 14 slime
testforblock 2 181 14 oak_log ["pillar_axis"="x"]
""".splitlines()

def check_recovery():
    opts=dict.fromkeys(on,False)
    opts.update(infiniteBlock=True,detachedBlock=True,pistonRecovery=True,diagnostics=True)
    empty="testforblock 3 180 14 air"
    log='testforblock 3 180 14 oak_log ["pillar_axis"="x"]'
    remove="setblock 0 180 14 air"
    clear="setblock 3 180 14 air"
    stop="setblock 2 180 14 air"
    retract=["setblock -1 180 14 air","@0.5",empty]
    s=run("recovery-stroke",opts,oak_stroke+[empty,"setblock 2 181 14 air"]+retract)
    assert "Air | detached 3,180,14 minecraft:oak_log" in s
    s=run("recovery-off",{**opts,"pistonRecovery":False},[empty,remove,"@0.45",empty,
           'setblock 0 180 14 sticky_piston ["facing_direction"=4]'])
    assert "Air | restored " in s
    s=run("recovery-reload",opts,[empty,remove,"@0.35",log,
        'setblock 0 180 14 piston ["facing_direction"=4]',clear,"@0.35",empty,
        "setblock 0 180 14 stone","@0.35",log]+[clear,"@0.2",log]*16+[
        "setblock 3 180 14 chest","@0.35","testforblock 3 180 14 chest",
        'setblock 3 180 14 oak_log ["pillar_axis"="z"]',"@0.3",
        'testforblock 3 180 14 oak_log ["pillar_axis"="z"]',clear,"@0.35",log,
        stop,"@0.3",clear,"@0.35",empty])
    assert "Air | removed 3,180,14" in s
    # Physical samples use the null data slot. Confirm this record survives restart.
    opts["detachedBlock"]=False
    run("recovery-physical",opts,oak_stroke+[empty]+retract)
    s=run("recovery-physical-reload",opts,[empty,remove,"@0.35",log,
          "setblock 2 181 14 air","@0.3",clear,"@0.35",empty])
    assert "Air | removed 3,180,14" in s
    print("PASS | recovery stroke, retraction, toggle, restart, pistons, obstruction, 16 refills, physical and detached samples")

def check_directions():
    opts=dict.fromkeys(on,False)
    opts.update(infiniteBlock=True,detachedBlock=True,pistonRecovery=True,diagnostics=True)
    # The eastbound rig has its base across X=0 from the target chunk.
    rigs=[(-1,195,10,1,0,4),(5,199,10,-1,0,5),(5,203,10,0,1,2),(5,207,10,0,-1,3)]
    cmds=["fill -2 194 7 6 208 13 air"]
    targets=[]
    for x,y,z,dx,dz,f in rigs:
        def pos(i,h=0):
            return f"{x+dx*i} {y+h} {z+dz*i}"
        cmds.extend([f'setblock {pos(0)} piston ["facing_direction"={f}]',
            f"setblock {pos(1)} slime",f"setblock {pos(1,1)} glass",
            f"setblock {pos(2,-1)} dirt",f"setblock {pos(2)} sunflower",
            f"setblock {pos(-1)} redstone_block","@0.45",f"testforblock {pos(2)} slime",
            f"testforblock {pos(2,1)} glass",f"setblock {pos(2,1)} air",
            f"setblock {pos(-1)} air"])
        targets.append((pos(0),pos(2),pos(3)))
    for count in (0,2,4):
        if count:
            cmds.extend(f"setblock {base} air" for base,_,_ in targets[count-2:count])
        cmds.append("@0.5")
        for i,(_,_,out) in enumerate(targets):
            cmds.append(f"testforblock {out} "+("glass" if i<count else "air"))
    cmds.extend(f"setblock {slime} air" for _,slime,_ in targets)
    cmds.extend(["@0.4","fill -2 194 7 6 208 13 air"])
    s=run("recovery-directions",opts,cmds)
    for _,_,out in targets:
        assert "Air | detached "+out.replace(" ",",")+" minecraft:glass" in s
    print("PASS | four horizontal piston directions, independent release, loaded chunk boundary")

def check_detached():
    opts=dict.fromkeys(on,False)
    opts.update(infiniteBlock=True,detachedBlock=True,diagnostics=True)
    # Confirm one normal piston stroke and remove the physical sample.
    stage=oak_stroke+"""testforblock 3 180 14 oak_log ["pillar_axis"="x"]
setblock 2 181 14 air
setblock 3 180 14 air
@0.3
testforblock 3 180 14 oak_log ["pillar_axis"="x"]
setblock 2 181 14 stone
setblock 3 180 14 iron_block
@0.3
testforblock 3 180 14 iron_block
setblock 3 180 14 air
@0.3
testforblock 3 180 14 oak_log ["pillar_axis"="x"]
testforblock 2 181 14 stone""".splitlines()
    s=run("detach",opts,stage)
    assert "Air | detached 3,180,14 minecraft:oak_log" in s
    run("detach-off",{**opts,"detachedBlock":False},[
        "setblock 3 180 14 air","@0.45","testforblock 3 180 14 air"])
    # Enabling the new option must not rebind an older, immediate source.
    s=run("detach-reload",{**opts,"pistonRecovery":True},[
        'testforblock 3 180 14 oak_log ["pillar_axis"="x"]',
        "testforblock 2 181 14 stone","setblock 3 180 14 chest",
        "@0.35","testforblock 3 180 14 chest","setblock 3 180 14 air",
        "@0.3",'testforblock 3 180 14 oak_log ["pillar_axis"="x"]',
        "setblock 2 180 14 air","@0.25","setblock 3 180 14 air",
        "@0.4","testforblock 3 180 14 air"])
    assert "Air | removed 3,180,14" in s
    # Light the frame after the move and after removing the sample.
    start=active[:active.index("setblock 3 180 6 fire")]
    portal=start+["setblock -1 180 6 redstone_block","@0.22",
                  "setblock 2 181 6 air","setblock 3 180 6 fire",
                  "@0.5","testforblock 3 180 6 air","testfor @e[type=item,x=0,y=181,z=6,r=4]"]
    s=run("detach-portal",{**opts,"infiniteBlock":False,"portalBlock":True},portal)
    assert "Air | portal window 3,180,6" in s and s.count("Air | dropped minecraft:portal")==1
    late=start+["setblock -1 180 6 redstone_block","@1.5","setblock 3 180 6 fire",
                "@0.45","testforblock 3 180 6 portal"]
    s=run("detach-expired",{**opts,"infiniteBlock":False,"portalBlock":True},late)
    assert "Air | portal window 3,180,6" in s and "Air | dropped" not in s
    print("PASS | detached oak axis, blocked output, switch, reload, dismantle, portal window and expiry")

try:
    if "--directions" in sys.argv:
        check_directions()
        sys.exit(0)
    if "--recovery" in sys.argv:
        check_recovery()
        sys.exit(0)
    if "--detached" in sys.argv:
        check_detached()
        sys.exit(0)
    s=run("active",on,active)
    for msg in ("Air | active 3,180,14 minecraft:glass","Air | cleared bedrock 3,180,10",
                "Air | dropped minecraft:portal","Magic | paired",
                "Nesting | hopper allowed=1","Could not replace none slot 0 with 1 * Gold Ingot",
                "Replaced slot.container slot 0 with 1 * Emerald","Could not replace none slot 0 with 1 * Iron Ingot"):
        assert msg in s,msg
    assert re.search(r"Found .*Portal",s)
    assert s.count("Air | armed")==3
    # Leave a fresh saved generator, then take it apart while disabled.
    start=active.index("fill -1 179 13 5 183 15 air")
    stop=active.index("fill -1 184 9 5 188 11 air")
    s=run("restart",on,restart+active[start:stop])
    # Other rigs can persist in LegacyTest. Verify this source before the
    # next activation, then require an unchanged number across the off run.
    restored=re.search(r"Air \| restored ([1-9][0-9]*)\b",s)
    assert restored and "Air | removed 3,180,14" in s
    assert s.index("Air | removed 3,180,14") < s.index("Air | active 3,180,14 minecraft:glass")
    s=run("disabled",old,disabled)
    assert "Air |" not in s and "Nesting |" not in s
    assert "Replaced slot.container slot 0 with 1 * Diamond" in s
    assert "Could not replace none slot 0 with 1 * Emerald" in s
    assert json.loads(config.read_text())=={**old,**dict.fromkeys(new,False)}
    # Reuse its coordinates for a bedrock-only action without re-enabling
    # infiniteBlock. A stale source must not block the one-shot.
    single=dict.fromkeys(on,False)
    single.update(airBedrock=True,diagnostics=True)
    bed=active[start:active.index("setblock -1 180 14 redstone_block")]+[
        "setblock 3 180 14 bedrock","setblock 4 180 14 bedrock",
        "setblock -1 180 14 redstone_block","@0.8",
        "testforblock 3 180 14 air","testforblock 4 180 14 bedrock"]
    s=run("same-site",single,bed)
    assert re.search(r"Air \| restored "+restored[1]+r"\b",s)
    assert "Air | cleared bedrock 3,180,14" in s
    assert "Air | active" not in s
    print("PASS | enabled, restart, disabled, migration and same-site one-shot")
finally:
    if saved is None:config.unlink(missing_ok=True)
    else:config.write_bytes(saved)
