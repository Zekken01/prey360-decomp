# Prey (Xbox 360) Decompilation

A byte-matching decompilation of the Xbox 360 version of **Prey** (Human Head Studios, ported by Venom Games, 2006), in progress.

The target is the retail `default.xex`, linked on 2006-06-08 with Xbox 360 XDK 2.0.2732. Its compiler is MSVC 14.00.2712 for PowerPC. The engine and the game are linked into one executable.

## Status

Early. The toolchain is confirmed and the shared code compiles for Xenon.

| Part | Compiles for Xenon | Found in retail |
|---|---|---|
| idLib | 52 of 53 files (Venom's AltiVec SIMD not written yet) | 346 functions placed uniquely (118 byte-identical, 228 identical after address masking) |
| Game (Prey SDK project) | 231 of 231 files | idLib + game + engine linked together: 11,485 functions placed (2,580 byte-identical, 8,905 after masking; about 3,400 of them placed through calls, vtables, data references and the initializer table) |
| Engine (Doom 3 based) | cm, framework, ui, AAS files, sys_local: 75 files. Renderer: 53 of 59, including id's back end, which compiles against OpenGL enum values but only matches where Venom kept id's logic (Venom rewrote the drawing for D3D9). Sound: snd_shader.cpp, snd_wavefile.cpp. System: Venom's `sys/xenon` started (`xenon_main.cpp`), plus Doom 3's `win_net.cpp` and `win_shared.cpp` adapted the way Venom did. | counted with the game above |
| XDK libraries | not decompiled (linked as shipped) | 4,067 functions, 2.36 MB found by `tools/libmatch.py` |
| Venom platform code (D3D9 renderer, XAudio, BPak, Xbox Live) | not started | |

Retail has 16,362 functions in `.pdata`, plus leaf functions without unwind data (24,297 in all,
8,468,500 bytes). `tools/coverage.py` splits that code:

| Retail code | Functions | Bytes | Share |
|---|---|---|---|
| Ours, placed (EXACT or MASKED) | 9,201 | 2,110,928 | 24.9% |
| XDK libraries | 3,913 | 2,338,108 | 27.6% |
| Paired with one of ours, not matching yet | 3,181 | 2,466,584 | 29.1% |
| Not identified (mostly Venom code: renderer, sound, paks, Live) | 8,002 | 1,552,880 | 18.3% |

Some of our functions are not in retail at all: retail was linked with `/OPT:REF`, so unreferenced
code (like `idMatX::Test`) was dropped, and Venom removed features (render and command demos, AVI
capture, master servers). Removed features are kept in the source behind `#ifndef _XENON`.

What is known about the build, and what has been fixed so far, is logged in [PLAN.md](PLAN.md) under "Findings so far". Highlights:

- **Compiler flags:** the Prey SDK's VS2005 Release settings plus `/GL`. Some functions are byte-identical with no source changes.
- **Link-time code generation:** Prey's own objects were compiled with `/GL`. Code is generated at link time, so matching is checked on a linked image, not on single objects.
- **HH build switches:** the source already has `XENON`, `VENOM` and `GAMEPAD_SUPPORT` switches. The 360 build turns them on.

## Requirements

- Windows 10 or 11.
- **Prey for Xbox 360**, your own copy: `default.xex`, decrypted and decompressed to a PE image.
  [openpr06-x360menu](https://github.com/Zekken01/openpr06-x360menu) has `tools/xex_unpack.ps1`.
- **Xbox 360 XDK 2.0.2732** (`XDKSetupXenon2732.exe`, April 2006). Only its compiler, headers and libraries are used.
- Python 3, Git for Windows (Git Bash), 7-Zip.
- [capstone](https://pypi.org/project/capstone/) for the disassembly tools.

## Setup

1. **XDK.** Unpack the installer with 7-Zip and extract `XDK\bin\win32`, `XDK\include` and `XDK\lib\xbox` from `2.cab`:

   ```
   7z x -t# XDKSetupXenon2732.exe -oraw
   7z x raw\2.cab "XDK\bin\win32\*" "XDK\include\*" "XDK\lib\xbox\*" -oxdk
   ```

   The tools look for `..\xdk2732\xdk\XDK` next to the repository. Set `PREY360_XDK` to use another folder.
   `tools/xdk.py` writes the VC80 runtime manifests that the installer would normally register. Without them, `link.exe` and `dumpbin.exe` open an R6034 dialog and hang.

2. **Original image.** Put the decrypted PE at `orig/default.pe`, or set `PREY360_ORIG`.

3. **capstone.** `pip install --target ..\pylib capstone`, or set `PYLIB` to where it is installed.

In Git Bash, set `MSYS2_ARG_CONV_EXCL='*'` first. Otherwise MSYS turns `/O2`-style options into paths.

## Building and matching

```
python tools/cc.py $(cat config/files_idlib.txt)                       # idLib
python tools/cc.py $(cat config/files_game.txt)                        # game
python tools/cc.py $(cat config/files_engine.txt)                      # engine
python tools/match.py all build/obj                                    # link everything + search retail
python tools/match.py idlib build/obj/idLib                              # or one part
python tools/fuzzy.py idlib                                              # place near misses
python tools/cmp.py idlib <symbol> [retail VA]                           # side-by-side diff
python tools/worklist.py all                                             # near misses, fewest differences first
python tools/quick.py - <symbol> <retail VA>                             # one function, no link
```

| Tool | What it does |
|---|---|
| `tools/cc.py` | Compiles sources with the retail flags into `build/obj/`. |
| `tools/match.py` | Links objects with `/LTCG`, once plainly and once with every function exported, and finds each function in the retail `.text`. Writes `config/match_<name>.txt`. |
| `tools/fuzzy.py` | Finds the most similar unclaimed retail function near a file's placed functions. Writes `config/fuzzy_<name>.txt`. |
| `tools/cmp.py` | Shows our function and a retail address side by side. `!` marks real differences, `~` address-only differences. |
| `tools/rdis.py` | Disassembles retail code and shows the strings a function references. |
| `tools/diffpat.py`, `tools/offdelta.py`, `tools/bigoff.py` | Cluster near-miss differences: first differing instructions, struct displacement changes, large (lis/addis) offsets. |
| `tools/layout.py` | Prints MSVC's layout and vtable for a class (`/d1reportSingleClassLayout`). |
| `tools/xref.py` | Finds retail functions that reference a string or an address (vtables, globals). |
| `tools/rtti.py` | Recovers class names and vtables from MSVC RTTI. Writes `config/vtables.txt`; `--compare <link>` lists classes whose slot count differs. |
| `tools/libmatch.py` | Finds XDK library functions in retail from the `.lib` objects and their relocations. Writes `config/libmatch.txt`. |
| `tools/strpair.py` | Pairs unplaced functions with retail functions that reference the same strings, or (for functions Venom changed) the most overlapping strings. |
| `tools/xprop.py` | Places functions through the calls, vtables, data references (globals, strings) and static initializer table of matched code (run by `match.py`). Writes `config/xprop_<name>.txt`; resolved ones become EXACT/MASKED in the match file. |
| `tools/coverage.py` | Splits the retail `.text` into ours (placed), XDK library, paired with one of ours (near miss) and unknown. Writes `config/coverage_<name>.txt`. |
| `tools/worklist.py` | Ranks near misses (call-graph, fuzzy and string pairs) by how many instructions still differ. Writes `config/worklist_<name>.txt`. |
| `tools/quick.py` | Compiles one file without `/GL` and diffs one function against a retail address in about a second. `-` as the file finds its source from `build/link/all.map`. |
| `tools/funcsplice.py` | Puts another version of named functions (for example Doom 3's) behind a preprocessor switch. |
| `tools/firstdiff.py` | Prints the first differences of each near-miss function in the worklist, to spot shared causes (field offsets, constants, signedness). |
| `tools/ppcmask.py` | Masks address bits in PowerPC code. The retail dump has no usable relocations. |

## Repository layout

| Path | Contents |
|---|---|
| `src/` | Source, imported from [prey-decomp](https://github.com/Zekken01/prey-decomp) (Mac 1.2) and being adapted to the 360 build. Xenon changes are marked `XENON`. |
| `tools/` | Build and comparison tools. |
| `config/` | File lists, match results, recovered vtables. |
| `PLAN.md` | Plan, target facts and the findings log. |

`build/`, `orig/` and `scratch/` are not committed.

## Sources

The source starts from the Mac decompilation, which is built on the Doom 3 GPL source and the Prey SDK.

This repository contains source code and tools only. It contains no game data, no original binaries and no Microsoft XDK files. To build and verify it you need your own copy of Prey for Xbox 360 and the matching XDK.
