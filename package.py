"""Package only this project's sources or one target DLL. No game or SDK files."""
from pathlib import Path
import hashlib
import json
import struct
import re
import zipfile

ROOT=Path(__file__).resolve().parent
OUT=ROOT/"dist"
OUT.mkdir(exist_ok=True)
docs=["docs/title.png","docs/search.png","docs/presets.png","docs/more.png","docs/gameplay.png","docs/fixes.png","README.md","GUIDE.md","装置核对.md","验证记录.md","config.example.json","azalea-only.json","all-on.json"]
# Configuration presets are kept in sync with the options actually parsed.
VERSION="0.5.11"
rows=re.findall(r'^FEATURE\((\w+), (true|false), "([^"]+)", "([^"]+)"\)',
                (ROOT/"src/Toggles.inc").read_text(encoding="utf-8"),re.M)
flags={key for key, *_ in rows}|{"diagnostics"}
assert len(flags)==49 and len(rows)==48
assert {k for k,d,_,_ in rows if d=="false"}=={"gatewaySand","endPortalSand","magicBedrock","pickleBedrock","magicWater","gatewayBlocks","immortalMob","detachedBlock","pistonRecovery","javaWeakLoading","netherRoof","infiniteBlock","airBedrock","shulkerNesting","portalBlock","instantDeath","endPortalLava","hostileScaling","zeroLooting","projectilePortal","entityPortal","riderPortal","riderGateway","witherBreak","witherHits","oakDirt","jungleBranch","mangroveRoot","R1","D1","F13","S3","S2","S7","D3a","D4","D5"}
adapter=json.loads((ROOT/"client/modmenu.json").read_text(encoding="utf-8"))
editor,=adapter["config"]["files"]
assert editor["path"]=="config/config.json" and editor["listedOnly"] and editor["hidden"]==["diagnostics"]
options=[o for s in editor["sections"] for o in s["options"]]
assert len(options)==len(rows)
assert sorted(options,key=lambda o:o["key"])==sorted([
    {"key":key,"label":label,"description":helptext} for key,_,label,helptext in rows
],key=lambda o:o["key"])
# ModMenuBE and the title menu must group the same keys in the same order.
view=(ROOT/"src/TitleView.h").read_text(encoding="utf-8")
native_groups=re.findall(r'^    \{[01],"([^"]+)",(?:true|false),\{([^}]+)\}\},$',view,re.M)
assert len(native_groups)==8
assert [("特性恢复 · "+name,re.findall(r"Feature::(\w+)",ids)) for name,ids in native_groups]==[
    (s["title"],[o["key"] for o in s["options"]]) for s in editor["sections"] if s["title"].startswith("特性恢复")
]
for preset,disabled in [
    ("config.example.json",{"diagnostics","gatewaySand","endPortalSand","magicBedrock","pickleBedrock","magicWater","gatewayBlocks","immortalMob","detachedBlock","pistonRecovery","javaWeakLoading","netherRoof","infiniteBlock","airBedrock","shulkerNesting","portalBlock","instantDeath","endPortalLava","hostileScaling","zeroLooting","projectilePortal","entityPortal","riderPortal","riderGateway","witherBreak","witherHits","oakDirt","jungleBranch","mangroveRoot","R1","D1","F13","S3","S2","S7","D3a","D4","D5"}),
    ("all-on.json",{"diagnostics"}),
    ("azalea-only.json",flags-{"azalea","floweringAzalea"}),
]:
    options=json.loads((ROOT/preset).read_text())
    assert set(options)==flags and all(options[n] is (n not in disabled) for n in flags)
checksums=[]
bins=set()

def pack(side, files):
    path=OUT/f"BedrockLegacy-{VERSION}-26.60-{side}.zip"
    with zipfile.ZipFile(path,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for src, arc in files:
            z.write(ROOT/src,arc)
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None and len(z.namelist())==len(files)
        if side!="source":
            m=json.loads(z.read("mods/BedrockLegacy/manifest.json"))
            assert m["platform"]==side and m["version"]==VERSION and m["entry"]=="BedrockLegacy.dll"
    checksums.append(hashlib.sha256(path.read_bytes()).hexdigest()+"  "+path.name)
    print(path.name,path.stat().st_size)

for side in ("client","server"):
    dll=f".out/{side}/BedrockLegacy.dll"
    b=(ROOT/dll).read_bytes()
    offset=struct.unpack_from("<I",b,60)[0]
    if b[offset:offset+6]!=b"PE\0\0\x64\x86" or any(k in b for k in (b"LegacyLab",b"T5 LIGHT",b"T5 BONUS",b"LAB ",b"SimulatedPlayer")):
        raise ValueError("Expected a Windows x64 release build")
    bins.add(hashlib.sha256(b).digest())
    items=[(dll,"mods/BedrockLegacy/BedrockLegacy.dll"),(side+"/manifest.json","mods/BedrockLegacy/manifest.json")]
    if side=="client":
        items.append(("client/modmenu.json","mods/BedrockLegacy/modmenu.json"))
    pack(side,items+[(n,"BedrockLegacy-docs/"+n) for n in docs])

assert len(bins)==2
sources=docs+[".github/ISSUE_TEMPLATE/feature.yml",".github/ISSUE_TEMPLATE/bug.yml",".github/ISSUE_TEMPLATE/config.yml","build.py","dependencies.json","package.py",".gitignore","server/manifest.json","client/manifest.json",
              "src/Features.h","src/Toggles.inc","src/Settings.h","src/TitleView.h","src/TitleMenu.h",
              "tests/title.cpp","client/modmenu.json","src/Rules.h","src/Main.cpp","src/Arrows.h","src/Machines.h","src/EndSand.h","src/GatewayBlocks.h","src/GateRouting.h","tests/gate_stress.cpp","src/Immortal.h","src/Air.h","src/Nesting.h","src/Gameplay.h","src/Legacy5.h","tests/Legacy5Probe.h","tests/legacy5.py","src/Loot.h","src/Travel.h","src/Weak.h","tests/roof.py","tests/loading.py","src/Trees.h","tests/rules.cpp","tests/arrow_stress.cpp","tests/Probe.h","tests/BoxProbe.h","tests/GameplayProbe.h","tests/gameplay.py","tests/lab.py","tests/moving_air.py"]
pack("source",[(n,"BedrockLegacy-26.60/"+n) for n in sources])
(OUT/"SHA256SUMS.txt").write_text("\n".join(checksums)+"\n",encoding="ascii")
