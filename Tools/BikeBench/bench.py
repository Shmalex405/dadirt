"""Build and run the bike component benches outside Unreal.

    python Tools/BikeBench/bench.py list                      every bench
    python Tools/BikeBench/bench.py fork shock                build everything, run two benches
    python Tools/BikeBench/bench.py --only Suspension fork    build Common + Suspension only, run 'fork'
    python Tools/BikeBench/bench.py all                       run every bench

The bike physics library (Bike/<Area>/*.cpp) is plain C++ with no Unreal
headers, so it compiles in seconds with Visual Studio's own compiler. An area
lives in one of two places:
  Source/BikeLab/Bike/<Area>/   staging: outside every Unreal module, so the game
                                build never sees work in progress there
  Source/DaDirt/Bike/<Area>/    integrated: compiled into the game as well
A part moves from the first to the second (same relative path, so its
#includes do not change) once it also compiles under Unreal. Files directly in
Source/DaDirt/Bike/ (no subfolder) are the Unreal glue and are not built here.

--only builds just the Common folder plus the named area folders. Use it while
someone else's area might be half-written: their compile error cannot stop
yours. Each set of areas builds into its own folder under Intermediate/BikeBench,
so two benches can build at the same time.

The build is as strict as the game build: /W4, shadowed names are errors (they
are in Unreal), and UEMacroTraps.h is force-included so that a name the engine
defines as a macro (PI, check, ensure, ...) fails here and not later.
"""
import glob
import os
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
ROOTS = [os.path.join(ROOT, "Source", "DaDirt"), os.path.join(ROOT, "Source", "BikeLab")]
HERE = os.path.join(ROOT, "Tools", "BikeBench")

VS_CANDIDATES = [
    r"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
    r"C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat",
    r"C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat",
]


def find_vcvars():
    for p in VS_CANDIDATES:
        if os.path.exists(p):
            return p
    sys.exit("bench.py: cannot find vcvars64.bat (Visual Studio 2022 C++ tools)")


def area_dirs():
    """Area name -> its folder, from both roots. An area in both is an error."""
    found = {}
    for root in ROOTS:
        bike = os.path.join(root, "Bike")
        if not os.path.isdir(bike):
            continue
        for d in sorted(os.listdir(bike)):
            path = os.path.join(bike, d)
            if not os.path.isdir(path):
                continue
            if d in found:
                sys.exit(f"bench.py: area '{d}' exists in both {found[d]} and {path}; one copy must go")
            found[d] = path
    return found


def sources(areas):
    files = [os.path.join(HERE, "BikeBenchMain.cpp")]
    for name, path in sorted(area_dirs().items()):
        if areas is not None and name != "Common" and name not in areas:
            continue
        files += sorted(glob.glob(os.path.join(path, "**", "*.cpp"), recursive=True))
    return files


def build(areas):
    tag = "all" if areas is None else "_".join(sorted(areas))
    out_dir = os.path.join(ROOT, "Intermediate", "BikeBench", tag)
    obj_dir = os.path.join(out_dir, "obj").replace("\\", "/") + "/"   # a trailing backslash would escape the quote
    os.makedirs(obj_dir, exist_ok=True)
    exe = os.path.join(out_dir, "bikebench.exe")
    flags = [
        "/nologo", "/std:c++20", "/O2", "/EHsc", "/W4", "/permissive-", "/utf-8", "/MP",
        "/Zc:__cplusplus",
        "/we4456", "/we4457", "/we4458", "/we4459",   # shadowed names: errors in Unreal too
        "/we4244",                                     # double -> float without a cast
        "/wd4100",                                     # unused parameter (benches take B)
        "/FI" + os.path.join(HERE, "UEMacroTraps.h"),
        "/I" + ROOTS[0], "/I" + ROOTS[1],
        "/Fo" + obj_dir, "/Fe" + exe,
    ]
    srcs = sources(areas)
    bat = os.path.join(out_dir, "build.bat")
    with open(bat, "w") as f:
        f.write("@echo off\n")
        f.write(f'call "{find_vcvars()}" >nul 2>&1\n')   # it complains about vswhere and still works
        f.write("cl " + " ".join(f'"{a}"' for a in flags + srcs) + "\n")
    env = dict(os.environ)
    # Git Bash drops variables with parentheses in their names; vcvars needs this one to find vswhere.
    env.setdefault("ProgramFiles(x86)", r"C:\Program Files (x86)")
    r = subprocess.run(["cmd", "/c", bat], capture_output=True, text=True, env=env)
    # cl echoes each source name; keep only what matters
    lines = [l for l in (r.stdout + r.stderr).splitlines()
             if l.strip() and not l.strip().endswith(".cpp")]
    if lines:
        print("\n".join(lines))
    if r.returncode != 0:
        sys.exit(f"bench.py: build FAILED ({len(srcs)} files, areas: {tag})")
    return exe


def main():
    args = sys.argv[1:]
    areas = None
    if args and args[0] == "--only":
        areas = []
        args = args[1:]
        names = set(area_dirs())   # exact case: on Windows 'engine' would otherwise match the folder 'Engine'
        while args and args[0] in names:
            areas.append(args.pop(0))
        if not areas:
            sys.exit("bench.py: --only needs at least one area folder (" + ", ".join(sorted(names)) + ")")
    exe = build(areas)
    r = subprocess.run([exe] + (args or ["list"]))
    sys.exit(r.returncode)


if __name__ == "__main__":
    main()
