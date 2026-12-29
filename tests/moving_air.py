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
new={"infiniteBlock","airBedrock","shulkerNesting","portalBlock","instantDeath","endPortalLava","hostileScaling","zeroLooting","projectilePortal","entityPortal","riderPortal","riderGateway","witherBreak","witherHits","oakDirt","jungleBranch","mangroveRoot","R1","D1","F13","S3","S2","S7","D3a","D4","D5","endPortalSand","pickleBedrock","magicWater","gatewayBlocks","immortalMob"}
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
try:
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
