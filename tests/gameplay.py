"""Windows BDS lab only. Requires LEGACY_GAME_LAB=1 at compilation.
Use a disposable LegacyTest world. Alters blocks, entities, weather and difficulty.
"""
from pathlib import Path
import json
import os
import re
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
lab=root/".build/lab"
props=dict(line.split("=",1) for line in (lab/"server.properties").read_text().splitlines()
           if "=" in line and not line.startswith("#"))
if not (props.get("server-ip")=="127.0.0.1" and props.get("level-name")=="LegacyTest" and
        props.get("allow-list")=="true" and props.get("server-name")=="BedrockLegacy Lab"):
    raise RuntimeError("Use the loopback LegacyTest lab")
dll=root/".out/server/BedrockLegacy.dll"
if b"LegacyLab LOOT" not in dll.read_bytes():
    raise RuntimeError("Build with LEGACY_GAME_LAB=1")
config=lab/"mods/BedrockLegacy/config/config.json"
config.parent.mkdir(parents=True,exist_ok=True)
saved=config.read_bytes() if config.exists() else None
defaults=json.loads((root/"config.example.json").read_text())
cases={
    "combat":"""kill @e[type=!player,x=5,y=201,z=8,r=10]
@1.5
kill @e[type=item,x=5,y=201,z=8,r=10]
execute in the_end run kill @e[type=cow,x=100,y=50,z=0,r=10]
execute in the_end run kill @e[type=pig,x=100,y=50,z=0,r=10]
fill -1 199 2 13 205 14 air
fill 0 199 3 13 199 13 stone
fill 0 203 3 13 203 13 stone
fill 0 200 3 12 202 5 glass
fill 1 200 4 1 202 4 air
fill 4 200 4 4 202 4 air
fill 7 200 4 7 202 4 air
fill 10 200 4 10 202 4 air
setblock 12 199 12 emerald_block
@0.6
gamemode survival @a
summon skeleton 1.5 200 4.5
summon arrow 4.5 201 4.5
difficulty easy
summon cow 7.5 200 4.5
summon evocation_fang 7.5 200 4.5
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@1
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=5]
effect @a instant_health 1 5
@1.1
difficulty normal
summon cow 7.5 200 4.5
summon evocation_fang 7.5 200 4.5
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@1
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=5]
effect @a instant_health 1 5
@1.1
difficulty hard
summon cow 7.5 200 4.5
summon evocation_fang 7.5 200 4.5
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@1
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=5]
effect @a instant_health 1 5
@1.1
summon zombie 7.5 200 4.5
@0.5
damage @e[type=zombie,x=7,y=200,z=4,r=3] 100 entity_attack entity @a[c=1]
@1.2
testfor @e[type=xp_orb,x=7,y=200,z=4,r=3]
difficulty normal
setblock 12 199 12 stone
""".strip().splitlines(),
    "projectiles":"""kill @e[type=!player,x=5,y=201,z=8,r=10]
@1.5
kill @e[type=item,x=5,y=201,z=8,r=10]
execute in the_end run kill @e[type=cow,x=100,y=50,z=0,r=10]
execute in the_end run kill @e[type=pig,x=100,y=50,z=0,r=10]
fill -1 199 2 13 205 14 air
fill 0 199 3 13 199 13 stone
fill 0 203 3 13 203 13 stone
fill 0 200 3 12 202 5 glass
fill 1 200 4 1 202 4 air
fill 4 200 4 4 202 4 air
fill 7 200 4 7 202 4 air
fill 10 200 4 10 202 4 air
setblock 12 199 12 emerald_block
@0.6
gamemode survival @a
summon skeleton 1.5 200 4.5
summon arrow 4.5 201 4.5
difficulty hard
setblock 11 199 11 blue_wool
setblock 12 199 11 dirt
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@0.2
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=4]
effect @a instant_health 1 5
@0.65
setblock 11 199 11 red_wool
setblock 12 199 11 dirt
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@0.2
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=4]
effect @a instant_health 1 5
@0.65
setblock 11 199 11 orange_wool
setblock 12 199 11 dirt
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@0.2
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=4]
effect @a instant_health 1 5
@0.65
setblock 11 199 11 blue_wool
setblock 12 199 11 obsidian
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@0.2
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=4]
effect @a instant_health 1 5
@0.65
setblock 11 199 11 red_wool
setblock 12 199 11 obsidian
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@0.2
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=4]
effect @a instant_health 1 5
@0.65
setblock 11 199 11 gold_block
setblock 12 199 11 dirt
summon cow 10.5 200 4.5
summon minecart 5.5 200.4 11.5
setblock 11 199 12 emerald_block
@0.2
setblock 11 199 12 stone
kill @e[type=cow,x=9,y=200,z=4,r=4]
effect @a instant_health 1 5
@0.65
difficulty normal
setblock 12 199 12 stone
""".strip().splitlines(),
    "combined":"""kill @e[type=!player,x=5,y=201,z=8,r=10]
@1.5
kill @e[type=item,x=5,y=201,z=8,r=10]
execute in the_end run kill @e[type=cow,x=100,y=50,z=0,r=10]
execute in the_end run kill @e[type=pig,x=100,y=50,z=0,r=10]
fill -1 199 2 13 204 14 air
fill 0 199 3 12 199 13 stone
fill 0 200 3 12 201 5 glass
fill 0 200 9 12 201 11 glass
fill 1 200 4 1 201 4 air
fill 1 200 10 1 201 10 air
fill 4 200 4 4 201 4 air
fill 4 200 10 4 201 10 air
fill 7 200 4 7 201 4 air
fill 7 200 10 7 201 10 air
fill 10 200 4 10 201 4 air
fill 10 200 10 10 201 10 air
setblock 1 200 4 campfire
setblock 4 200 4 soul_campfire
setblock 7 200 4 campfire ["extinguished"=true]
setblock 10 200 4 fire
setblock 1 200 10 campfire
setblock 4 200 10 soul_campfire
setblock 7 200 10 campfire
setblock 10 200 10 campfire
setblock 10 199 10 emerald_block
weather clear 600
fill 0 204 3 12 204 12 glass
summon minecart 1.5 200.8 4.5
summon hopper_minecart 4.5 200.8 4.5
summon minecart 7.5 200.8 4.5
summon minecart 10.5 200.8 4.5
summon cow 1.5 200.8 10.5
summon pig 4.5 200.8 10.5
summon zombie 7.5 200.8 10.5
fill 5 203 8 9 203 12 stone
setblock 10 201 10 diamond_block
setblock 10 201 10 air destroy
@0.4
setblock 1 200 10 stone
@0.75
@1.4
testfor @e[type=xp_orb,x=10,y=200,z=10,r=2]
testfor @e[type=item,x=6,y=200,z=6,r=10]
testfor @e[type=minecart,x=7,y=200,z=4,r=1]
setblock 10 199 10 stone
""".strip().splitlines(),
    "baseline":"""kill @e[type=!player,x=5,y=201,z=8,r=10]
@1.5
kill @e[type=item,x=5,y=201,z=8,r=10]
execute in the_end run kill @e[type=cow,x=100,y=50,z=0,r=10]
execute in the_end run kill @e[type=pig,x=100,y=50,z=0,r=10]
fill -1 199 2 13 204 14 air
fill 0 199 3 12 199 13 stone
fill 0 200 3 12 201 5 glass
fill 0 200 9 12 201 11 glass
fill 1 200 4 1 201 4 air
fill 1 200 10 1 201 10 air
fill 4 200 4 4 201 4 air
fill 4 200 10 4 201 10 air
fill 7 200 4 7 201 4 air
fill 7 200 10 7 201 10 air
fill 10 200 4 10 201 4 air
fill 10 200 10 10 201 10 air
setblock 1 200 4 campfire
setblock 4 200 4 soul_campfire
setblock 7 200 4 campfire ["extinguished"=true]
setblock 10 200 4 fire
setblock 1 200 10 campfire
setblock 4 200 10 soul_campfire
setblock 7 200 10 campfire
setblock 10 200 10 campfire
setblock 10 199 10 emerald_block
weather clear 600
fill 0 204 3 12 204 12 glass
summon minecart 1.5 200.8 4.5
summon hopper_minecart 4.5 200.8 4.5
summon minecart 7.5 200.8 4.5
summon minecart 10.5 200.8 4.5
summon cow 1.5 200.8 10.5
summon pig 4.5 200.8 10.5
summon zombie 7.5 200.8 10.5
fill 5 203 8 9 203 12 stone
setblock 10 201 10 diamond_block
setblock 10 201 10 air destroy
@0.4
setblock 1 200 10 stone
@0.75
@1.4
testfor @e[type=xp_orb,x=10,y=200,z=10,r=2]
testfor @e[type=item,x=6,y=200,z=6,r=10]
testfor @e[type=minecart,x=7,y=200,z=4,r=1]
setblock 10 199 10 stone
""".strip().splitlines(),
    "lavaOff":"""kill @e[type=!player,x=5,y=201,z=8,r=10]
@1.5
kill @e[type=item,x=5,y=201,z=8,r=10]
execute in the_end run kill @e[type=cow,x=100,y=50,z=0,r=10]
execute in the_end run kill @e[type=pig,x=100,y=50,z=0,r=10]
fill -1 199 2 13 204 14 air
fill 0 199 3 12 199 13 stone
fill 0 200 9 12 201 11 glass
fill 1 200 10 1 201 10 air
fill 4 200 10 4 201 10 air
fill 7 200 10 7 201 10 air
fill 10 200 10 10 201 10 air
setblock 1 200 10 end_portal
setblock 4 200 10 lava
setblock 7 200 10 end_portal
setblock 7 201 10 lava
setblock 10 200 10 end_portal
setblock 10 201 10 flowing_lava
summon pig 1.5 200.1 10.5
summon pig 4.5 200.1 10.5
summon cow 7.5 200.1 10.5
summon cow 10.5 200.1 10.5
@1
testforblock 7 200 10 end_portal
testforblock 7 201 10 lava
execute in the_end run testfor @e[type=cow]
summon cow 7.5 202.8 10.5
effect @e[type=cow,x=7,y=202,z=10,r=2] fire_resistance 10 0 true
summon blaze 10.5 200.1 10.5
@1.1
""".strip().splitlines(),
    "lavaOn":"""kill @e[type=!player,x=5,y=201,z=8,r=10]
@1.5
kill @e[type=item,x=5,y=201,z=8,r=10]
execute in the_end run kill @e[type=cow,x=100,y=50,z=0,r=10]
execute in the_end run kill @e[type=pig,x=100,y=50,z=0,r=10]
fill -1 199 2 13 204 14 air
fill 0 199 3 12 199 13 stone
fill 0 200 9 12 201 11 glass
fill 1 200 10 1 201 10 air
fill 4 200 10 4 201 10 air
fill 7 200 10 7 201 10 air
fill 10 200 10 10 201 10 air
setblock 1 200 10 end_portal
setblock 4 200 10 lava
setblock 7 200 10 end_portal
setblock 7 201 10 lava
setblock 10 200 10 end_portal
setblock 10 201 10 flowing_lava
summon pig 1.5 200.1 10.5
summon pig 4.5 200.1 10.5
summon cow 7.5 200.1 10.5
summon cow 10.5 200.1 10.5
@1
testforblock 7 200 10 end_portal
testforblock 7 201 10 lava
execute in the_end run testfor @e[type=cow]
summon cow 7.5 202.8 10.5
effect @e[type=cow,x=7,y=202,z=10,r=2] fire_resistance 10 0 true
summon blaze 10.5 200.1 10.5
@1.1
""".strip().splitlines(),
    "loot":"""kill @e[type=!player,x=5,y=201,z=8,r=10]
@1.5
kill @e[type=item,x=5,y=201,z=8,r=10]
execute in the_end run kill @e[type=cow,x=100,y=50,z=0,r=10]
execute in the_end run kill @e[type=pig,x=100,y=50,z=0,r=10]
fill -1 199 2 13 205 14 air
fill 0 199 3 13 199 13 stone
fill 0 203 3 13 203 13 stone
fill 6 200 3 8 202 5 glass
fill 7 200 4 7 202 4 air
setblock 12 199 12 emerald_block
@0.6
gamemode survival @a
replaceitem entity @a slot.weapon.mainhand 0 diamond_sword 1
summon blaze 7.5 200 4.5
@0.25
damage @e[type=blaze,x=7,y=200,z=4,r=3] 100 entity_attack entity @a[c=1]
@1.3
enchant @a looting 3
summon blaze 7.5 200 4.5
@0.3
damage @e[type=blaze,x=7,y=200,z=4,r=3] 100 entity_attack entity @a[c=1]
@1.3
fill 0 200 2 11 207 9 air
summon ghast 6.5 202 4.5
damage @e[type=ghast,x=6,y=202,z=4,r=6] 100 entity_attack entity @a[c=1]
@1.25
setblock 12 199 12 stone
""".strip().splitlines(),
}
switches={"combat":["hostileScaling","instantDeath"],"projectiles":["hostileScaling"],
          "combined":["campfireXP"],"baseline":[],"lavaOff":[],"lavaOn":["endPortalLava"],"loot":["zeroLooting"]}
# Additional opt-in fixtures. Use a clean lab with both sides of the portal
# kept loaded and no other portal within 128 blocks in the Nether.
extra={
    "travel":"""fill 5 99 10 12 105 14 air
fill 7 99 12 10 103 12 obsidian
fill 8 100 12 9 102 12 air
setblock 8 100 12 fire
@0.45
testforblock 8 100 12 portal
execute in nether run fill -6 94 -5 7 106 8 air
execute in nether run fill -6 93 -6 7 93 8 netherrack
@1.25
summon pig 8.5 100 12.5
@2.5
execute in nether run testfor @e[type=pig,x=1,y=100,z=1,r=140]
kill @e[type=!player,x=8,y=100,z=12,r=10]
execute in nether run kill @e[type=!player,x=0,y=100,z=0,r=55]
@1
fill 5 99 10 12 105 14 air
fill 7 99 12 10 103 12 obsidian
fill 8 100 12 9 102 12 air
fill 6 99 11 11 99 11 stone
fill 6 99 13 11 99 13 stone
fill 5 104 10 12 104 14 stone
time set midnight
setblock 11 99 12 emerald_block
setblock 11 99 12 stone
@5.7
setblock 9 100 12 fire
@1.5
execute in nether run testfor @e[type=spider]
execute in nether run testfor @e[type=skeleton]
execute in nether run kill @e[type=spider,x=1,y=100,z=1,r=12]
execute in nether run kill @e[type=skeleton,x=1,y=100,z=1,r=12]
@1.3
setblock 12 99 12 gold_block
@0.75
setblock 12 99 12 lapis_block
@0.75
setblock 12 99 12 iron_block
@1.1
setblock 12 99 12 air
kill @e[type=!player,x=8,y=100,z=12,r=10]
execute in nether run kill @e[type=!player,x=0,y=100,z=0,r=55]
@1
fill 5 99 10 12 105 14 air
fill -3 99 10 12 99 14 stone
fill -3 100 10 12 104 14 air
fill 6 99 11 11 99 11 stone
fill 6 99 13 11 99 13 stone
fill 5 104 10 12 104 14 stone
fill 7 100 11 7 102 13 stone
fill 10 100 11 10 102 13 stone
fill 8 100 11 9 102 11 stone
fill 8 100 13 9 102 13 stone
time set midnight
setblock 11 99 12 emerald_block
setblock 11 99 12 stone
@3
setblock 11 99 12 diamond_block
@1
testfor @e[type=skeleton,x=1,y=101,z=12,r=3]
setblock 11 99 12 stone""".splitlines(),
    "trees":"""time set noon
weather clear 600
fill -9 119 -8 10 159 10 air
fill -7 119 -7 6 119 8 dirt
fill -5 122 -5 5 124 5 dirt
place feature minecraft:fancy_oak_tree_feature 0 120 0
testforblock 0 120 0 oak_log
fill -5 122 -5 5 124 5 gold_block replace dirt
fill -9 120 -8 10 159 10 air
setblock 0 123 0 dirt
place feature minecraft:fancy_oak_tree_feature 0 120 0
testforblock 0 123 0 dirt
testforblock 0 120 0 oak_log
fill -9 120 -8 10 159 10 air
fill -6 123 -6 6 143 6 dirt
fill -1 122 -1 2 150 2 air
fill -2 119 -2 3 119 3 glowstone
fill 0 119 0 1 119 1 dirt
fill 0 120 0 1 120 1 jungle_sapling
gamerule randomtickspeed 600
@1.9
gamerule randomtickspeed 1
testforblock 0 122 0 jungle_log
fill -9 119 -8 10 159 10 air
fill -1 119 -1 2 119 2 dirt
fill 0 124 0 1 143 1 dirt
place feature minecraft:mega_jungle_tree_feature 0 120 0
testforblock 1 122 1 jungle_log
fill 0 124 0 1 143 1 gold_block replace dirt
fill -8 120 -8 8 152 11 air
fill -7 119 -7 6 119 8 dirt
fill -2 119 -2 2 119 2 glowstone
setblock 0 119 0 dirt
setblock 0 120 0 mangrove_propagule
setblock 0 121 0 dirt
gamerule randomtickspeed 600
@4
gamerule randomtickspeed 1
testforblock 0 121 0 dirt
testforblock 0 120 0 mangrove_propagule
testforblock 0 128 0 mangrove_log
fill -8 120 -8 8 152 11 air
fill -7 119 -7 6 119 8 dirt
fill -2 119 -2 2 119 2 glowstone
setblock 0 119 0 dirt
setblock 0 120 0 mangrove_propagule
setblock 0 121 0 mud
gamerule randomtickspeed 600
@4
gamerule randomtickspeed 1
testforblock 0 121 0 mud
testforblock 0 120 0 mangrove_propagule
testforblock 0 128 0 mangrove_log
fill -8 120 -8 8 152 11 air
fill -7 119 -7 6 119 8 dirt
fill -2 119 -2 2 119 2 glowstone
setblock 0 119 0 dirt
setblock 0 120 0 mangrove_propagule
setblock 0 121 0 muddy_mangrove_roots
gamerule randomtickspeed 600
@4
gamerule randomtickspeed 1
testforblock 0 121 0 muddy_mangrove_roots
testforblock 0 120 0 mangrove_propagule
testforblock 0 128 0 mangrove_log""".splitlines(),
    "wither":"""fill -2 206 0 14 218 15 air
fill 1 209 4 9 213 12 stone
fill 4 210 7 6 213 9 air
summon wither 5.5 210 8.5
@11
damage @e[type=wither,x=5,y=210,z=8,r=30] 2 entity_attack
@0.4
damage @e[type=wither,x=5,y=210,z=8,r=30] 2 entity_attack
@1.2
kill @e[type=wither,x=5,y=210,z=8,r=50]
@6""".splitlines(),
}
standard=list(cases)
cases.update(extra)
switches.update(travel=["projectilePortal","entityPortal","riderPortal","riderGateway"],
                trees=["oakDirt","jungleBranch","mangroveRoot"],wither=["witherBreak","witherHits"])
# Extra portal tests are opt-in. Use an isolated world with the End landing loaded.
base_portal="""difficulty normal
time set midnight
kill @e[type=!player,x=6,y=200,z=9,r=10]
execute in the_end run kill @e[type=!player,x=100,y=50,z=0,r=14]
@1.3
fill 0 198 4 12 210 14 air
fill 0 199 4 12 199 14 glass
fill 2 200 6 10 201 12 glass
fill 3 200 7 9 200 11 end_portal""".splitlines()
for case,liquid in (("slimeDry","air"),("slimeFlow","flowing_lava"),("slimeContact","lava"),("slimeFall","lava")):
    y=206 if case=="slimeFall" else 200.1
    cases[case]=base_portal+[f"fill 3 201 7 9 201 11 {liquid}","@0.4"]+[f"summon slime 6.5 {y} 9.5"]*32+["@1.2"]
    switches[case]=["endPortalLava","endPortalSand"]
for case in ("sweepLava","sweepDry","sweepRide"):
    marker="lapis_block" if case=="sweepRide" else "amethyst_block"
    liquid="lava" if case=="sweepLava" else "air"
    cases[case]=["gamerule mobgriefing false"]+base_portal+[f"fill 3 201 7 9 201 11 {liquid}",
                  f"setblock 12 199 14 {marker}","@16" if case=="sweepRide" else "@43","setblock 12 199 14 air","gamerule mobgriefing true"]
    switches[case]=["endPortalLava","endPortalSand","riderPortal"]
cases["rideStack"]="""difficulty normal
time set midnight
kill @e[type=!player,x=6,y=200,z=9,r=7]
execute in the_end run kill @e[type=zombie_nautilus,x=100,y=50,z=0,r=12]
execute in the_end run kill @e[type=drowned,x=100,y=50,z=0,r=12]
fill 0 198 4 12 210 14 air
fill 0 199 4 12 199 14 glass
fill 5 200 8 7 204 10 glass
fill 6 200 9 6 204 9 air
summon zombie_nautilus 6.5 200 9.5
ride @e[type=zombie_nautilus,x=6,y=200,z=9,r=3,c=1] summon_rider drowned
@0.5
testfor @e[type=drowned,x=6,y=200,z=9,r=3]
setblock 6 201 9 end_portal
setblock 6 200 9 end_portal
@1
testfor @e[type=drowned,x=6,y=200,z=9,r=10]
testfor @e[type=zombie_nautilus,x=6,y=200,z=9,r=10]
execute in the_end run testfor @e[type=zombie_nautilus,x=100,y=50,z=0,r=12]
execute in the_end run testfor @e[type=drowned,x=100,y=50,z=0,r=12]
@1""".splitlines()
switches["rideStack"]=["riderPortal"]
def run(case):
    options={key:key in switches[case] or key=="diagnostics" for key in defaults}
    config.write_text(json.dumps(options))
    name="gameplay-"+case
    subprocess.run([sys.executable,"-X","utf8",str(root/"tests/lab.py"),name,
                    "@wait-area","@0.7",*cases[case]],cwd=root,check=True,
                   stdout=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW|subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    s=re.sub(r"\x1b\[[0-9;]*m","",(root/(".build/session-"+name+".log")).read_text(encoding="utf8"))
    assert "Quit correctly" in s and "hook failed" not in s
    if case=="rideStack":
        start=s.index("Travel | crossing minecraft:zombie_nautilus + minecraft:drowned")
        sample=r"LegacyLab ride (\d+) minecraft:(drowned|zombie_nautilus) d=(\d+) id=(-?\d+) vehicle=(-?\d+) rider=(-?\d+)"
        before=re.findall(sample,s[:start])
        vehicle,passenger=next((uid,rider) for t,k,d,uid,v,rider in reversed(before)
                                 if k=="zombie_nautilus" and d=="0" and rider!="0")
        after=re.findall(sample,s[start:])
        assert after and {row[1] for row in after if row[0]==after[0][0]}=={"drowned","zombie_nautilus"}
        assert all(d=="2" and ((uid==vehicle and rider==passenger) or (uid==passenger and v==vehicle))
                   for t,k,d,uid,v,rider in after)
    if case.startswith("slime"):
        hp={int(v) for v in re.findall(r"minecraft:slime d2 .*?hp=(\d+)",s)}
        if case=="slimeDry":
            assert hp=={1,4,16},hp
        else:
            assert 12 in hp and hp<={1,12},hp
            if case!="slimeFall":
                assert "before transfer hp=0 minecraft:slime edge=1" in s
                assert "minecraft:slime lava=0 hp=3 last=6" not in s
    if case.startswith("sweep"):
        rows=re.findall(r"LegacyLab Sweep (\w+) (.+)",s)
        assert len({k for k,_ in rows})==91
        if case=="sweepRide":
            pairs=[(k,v) for k,v in rows if v.startswith("finish")]
            assert pairs and all("d=2" in v and "pair=1" in v for k,v in pairs),pairs
            assert not any(v in ("absent","setup-failed") for k,v in rows)
        print(case, "outcomes",sum(v.startswith("finish") for k,v in rows),flush=True)
    if case=="loot":
        rows=re.findall(r"LOOT minecraft:(\w+) (before|after).*?mean=([0-9.]+)",s)
        means=[float(v) for _,_,v in rows]
        assert len(means)==6 and all(abs(a-b)<.15 for a,b in zip(means,[.5,.5,1.25,2,1.25,2])),rows
        print(rows)
    if case=="lavaOn":
        assert "before transfer hp=6" in s and "cow d2 100,50,0 hp=6" in s
    if case=="lavaOff":assert "cow d2 100,50,0 hp=9" in s
    if case=="combat":
        for n,hp in [(6,16),(4,14),(1,11)]:
            assert f"arrow cow hp={n} player hp={hp}" in s
        assert "FastDeath | minecraft:zombie" in s and "Found Experience Orb" in s
    if case=="combined":
        assert "Campfire | removed XP orb" in s and "Minecart with Hopper" in s and "Block of Diamond" in s
    if case=="baseline":
        assert "Found Experience Orb" in s and "FIRE | ready" not in s
    if case=="projectiles":
        for t in (4194395,4194389,4194398):
            assert f"direct={t} difficulty=3 amount=6.000000 -> 9.000000" in s
    if case=="travel":
        for kind in ("fireball","wither_skull","wither_skull_dangerous"):
            assert f"minecraft:{kind} d=1" in s
        for trace in ("Travel | built","Travel | remounted 1 d=1","Travel | gateway","riding=1"):
            assert trace in s,trace
    if case=="trees":
        assert "Trees | jungleBranch" in s and "Trees | oakDirt" in s
        # All four trunk columns, including the first log of each side branch.
        assert "Successfully found the block at 1,122,1." in s
        after=s.split("Successfully found the block at 1,122,1.",1)[1]
        assert re.search(r"(?<![0-9])80 blocks filled",after)
        assert s.count("Successfully found the block at 0,121,0.")==3
        assert s.count("Trees | mangroveRoot")>=3 and "Successfully found the block at 0,128,0." in s
    if case=="wither":
        assert "destroy=9" in s and "destroy=1 " in s and "Applied damage to Wither" in s
    print(case,"PASS",flush=True)
try:
    for case in sys.argv[1:] or standard:run(case)
finally:
    if saved is not None:config.write_bytes(saved)
    else:config.unlink(missing_ok=True)
