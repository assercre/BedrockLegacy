"""Build against the local Windows x64 Bedrock runtime. Never edits the installation."""
from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import subprocess
import winreg
import zipfile

QUIET_FLAGS = subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS
ROOT = Path(__file__).resolve().parent
BUILD = ROOT / ".out"
VERSIONS = {"client": "26.60.14", "server": "26.60.7"}


def run(*args):
    result = subprocess.run(list(map(str, args)), cwd=BUILD, creationflags=QUIET_FLAGS,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.stdout:
        print(result.stdout.decode("utf-8", "replace"), flush=True)
    result.check_returncode()


def fetch(pair):
    name, spec, target = pair
    archive = BUILD / "downloads" / name
    cache = Path(os.environ.get("LEGACY_SDK_CACHE", BUILD))
    if (cache / "downloads" / name).is_file():
        archive = cache / "downloads" / name
    if not archive.is_file():
        part = archive.with_suffix(".tmp")
        run("curl.exe", "-fsSL", "--retry", "2", "--max-time", "180", spec["url"], "-o", part)
        part.replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != spec["sha256"]:
        raise ValueError(f"Checksum mismatch for {archive}")
    dest = BUILD / "headers" / target / (archive.stem + "-" + spec["sha256"][:10])
    if (cache / "headers" / dest.name / ".complete").exists() and name not in ("expected.hpp", "pcg-cpp.zip"):
        dest = cache / "headers" / dest.name
    dest.mkdir(exist_ok=True, parents=True)
    if name == "expected.hpp":
        (dest / "nonstd").mkdir(exist_ok=True)
        shutil.copyfile(archive, dest / "nonstd" / name)
        return name, dest
    marker = dest / ".complete"
    if not marker.exists():
        run("tar.exe", "-xf", archive, "-C", dest)
        marker.touch()
    if name == "prelink-release.zip":
        return name, dest / "prelink.exe"
    with zipfile.ZipFile(archive) as z:
        directory = dest / z.namelist()[0].split("/")[0] / spec["include"]
    if name == "pcg-cpp.zip":
        shutil.copytree(directory, dest / "pcg_cpp", dirs_exist_ok=True)
        return name, dest
    return name, directory


def toolchain():
    locator = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = Path(subprocess.check_output([locator, "-latest", "-products", "*", "-requires",
        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath",
        "-utf8"], encoding="utf-8", creationflags=QUIET_FLAGS).strip())
    version = (vs / "VC/Auxiliary/Build/Microsoft.VCToolsVersion.default.txt").read_text().strip()
    vc = vs / "VC/Tools/MSVC" / version
    clang = vs / "VC/Tools/Llvm/x64/bin"
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows Kits\Installed Roots") as key:
        kit = Path(winreg.QueryValueEx(key, "KitsRoot10")[0])
    sdk = max(p for p in (kit / "Include").glob("10.*") if (p / "um/Windows.h").exists())
    os.environ["PATH"] = os.pathsep.join([str(vc / "bin/Hostx64/x64"), str(clang), os.environ["PATH"]])
    os.environ["INCLUDE"] = os.pathsep.join(map(str, [vc / "include", sdk / "ucrt", sdk / "shared", sdk / "um", sdk / "winrt"]))
    os.environ["LIB"] = os.pathsep.join(map(str, [vc / "lib/x64", kit / "Lib" / sdk.name / "ucrt/x64", kit / "Lib" / sdk.name / "um/x64"]))


def build(side, base):
    base = base.resolve()
    loader = base / "mods/LeviLamina"
    version = VERSIONS[side]
    if json.loads((loader / "manifest.json").read_text(encoding="utf-8-sig"))["version"] != version:
        raise ValueError("This target needs LeviLamina " + version)
    spec = json.loads((ROOT / "dependencies.json").read_text())
    sdk = "LeviLamina-" + version + ".zip"
    entries = [(k, v, side) for k, v in spec.items() if k == sdk or not k.startswith("LeviLamina")]
    with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
        paths = dict(pool.map(fetch, entries))
    src = paths.pop(sdk)
    provider = paths.pop("SymbolProvider.zip")
    prelink = paths.pop("prelink-release.zip")
    inc = [src / s for s in ("client/windows", "client/common", "common/windows", "common/common")]
    if side == "server":
        inc = [src, src.parent / "src-server"]
    inc += list(paths.values())
    out = Path(side)
    (BUILD / out / "pre/lib").mkdir(exist_ok=True, parents=True)
    exports = subprocess.check_output(["dumpbin.exe", "/nologo", "/exports", loader / "LeviLamina.dll"], creationflags=QUIET_FLAGS)
    symbols = re.findall(rb"(?m)^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(\S+)", exports)
    (BUILD / out / "ll.def").write_bytes(b"LIBRARY LeviLamina.dll\nEXPORTS\n  " + b"\n  ".join(symbols) + b"\n")
    lib = out / "LeviLamina.lib"
    run("lib.exe", "/nologo", "/machine:x64", f"/def:{out}/ll.def", f"/out:{lib}")
    flags = ["/nologo", "/c", "/std:c++20", "/MD", "/O2", "/Zc:__cplusplus", "/EHsc", "/utf-8"]
    run("clang-cl.exe", *flags, f"/Fo{out}/sp.obj", provider / "SymbolProvider.cpp")
    defines = ["LL_PLAT_C" if side == "client" else "LL_PLAT_S", "NDEBUG", "_HAS_CXX23=1",
        "_AMD64_", "UNICODE", "NOMINMAX", "WIN32_LEAN_AND_MEAN", "FMT_HEADER_ONLY",
        "FMT_USE_FULL_CACHE_DRAGONBOX=1", "ENTT_PACKED_PAGE=128", "ENTT_SPARSE_PAGE=4096", "ENTT_NO_MIXIN"]
    if os.getenv("LEGACY_LAB")=="1": defines.append("LEGACY_LAB")
    if side=="server" and os.getenv("LEGACY_GAME_LAB")=="1": defines.append("LEGACY_GAME_LAB")
    if side=="server" and os.getenv("LEGACY_BOX_LAB")=="1": defines.append("LEGACY_BOX_LAB")
    run("clang-cl.exe", *flags, "/permissive-", "/bigobj", "-Wno-everything", "-Wdeprecated-declarations",
        *["/D"+d for d in defines], *["/I"+str(p) for p in inc], f"/Fo{out}/legacy.obj", ROOT / "src/Main.cpp")
    shutil.copyfile(base / "bedrock_runtime_data", BUILD / out / "bedrock_runtime_data")
    run(prelink, side + "-windows-x64", out / "pre", out / "bedrock_runtime_data", out / "legacy.obj", lib)
    run("link.exe", "/nologo", "/DLL", "/INCREMENTAL:NO", "/OPT:REF", "/OPT:ICF", "/MACHINE:X64",
        "/DELAYLOAD:bedrock_runtime.dll", f"/out:{out}/BedrockLegacy.dll", out / "legacy.obj", lib,
        out / "pre/lib/bedrock_runtime_api.lib", "kernel32.lib", "user32.lib", out / "sp.obj")
    print("Built", BUILD / out / "BedrockLegacy.dll")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("target", choices=["client", "server", "test"])
    parser.add_argument("instance", nargs="?", type=Path)
    opts = parser.parse_args()
    (BUILD / "downloads").mkdir(parents=True, exist_ok=True)
    toolchain()
    if opts.target == "test":
        run("clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/O2", "/utf-8",
            "/Fe:rules.exe", ROOT / "tests/rules.cpp")
        run(BUILD / "rules.exe")
        run("clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/O2", "/utf-8",
            "/Fe:gate_stress.exe", ROOT / "tests/gate_stress.cpp")
        run(BUILD / "gate_stress.exe")
        run("clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/O2", "/utf-8",
            "/Fe:arrow_stress.exe", ROOT / "tests/arrow_stress.cpp")
        run(BUILD / "arrow_stress.exe")
        dependency = json.loads((ROOT / "dependencies.json").read_text())["json.zip"]
        _, inc = fetch(("json.zip", dependency, "test"))
        run("clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/O2", "/utf-8",
            "/DNOMINMAX", "/DWIN32_LEAN_AND_MEAN", "/I"+str(inc), "/Fe:title.exe", ROOT / "tests/title.cpp")
        run(BUILD / "title.exe")
    elif opts.instance:
        build(opts.target, opts.instance)
    else:
        parser.error("Pass the 26.60 directory containing bedrock_runtime_data.")
