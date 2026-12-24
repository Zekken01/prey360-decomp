# Prey (Xbox 360) Decompilation

A byte-matching decompilation of the Xbox 360 version of **Prey** (Human Head Studios, ported by Venom Games, 2006), in progress.

The target is the retail `default.xex`, linked on 2006-06-08 with Xbox 360 XDK 2.0.2732. Its compiler is MSVC 14.00.2712 for PowerPC. The engine and the game are linked into one executable.

## Progress

**About 64% of the retail executable is decompiled and matching.** Leaving out Microsoft's
XDK libraries, which are linked in as shipped and never need decompiling, that is almost nine tenths of
the code there is to write (95%).

![done](https://img.shields.io/badge/done-63.8%25-brightgreen) ![close](https://img.shields.io/badge/close-3.3%25-yellow) ![XDK](https://img.shields.io/badge/XDK%20libraries-32.8%25-lightgrey) ![not started](https://img.shields.io/badge/not%20started-0.0%25-red)

The retail code is 8.47 MB in 24,297 functions. It splits like this:

| State | Share of retail code | Functions | What it means |
|---|---|---|---|
| **Done** | 63.8% | 17,594 | Our source compiles to the same machine code as retail. Most differ only in addresses, which change once everything is linked in the same order (3,640 are already byte-identical). |
| **Close** | 3.3% | 97 | We have the source and know which retail function it is, but the compiled code still differs: a struct layout, a changed line, or a Venom edit not found yet. |
| **XDK libraries** | 32.8% | 6,658 | Microsoft's C runtime, D3D, XAudio and system libraries. Linked as shipped; nothing to write. |
| **Not started** | 0.0% | 48 | Retail functions we have not tied to any source yet: small leftovers, most of them in the renderer and the network layer. |

"Done" counts a function that is equal in any of three test links. The strictest measure is the one link built the way
retail was (compiled with `/Gy-`, linked from `main` with `/OPT:REF`): 15,319 functions, 5.26 MB, are equal there.
About 93 functions (284 KB) still differ in it; `config/open.txt` lists them, and `tools/real.py` makes that list.

"Done" and "Close" come from `tools/coverage.py`, which looks for each function of our linked image in
retail. Retail keeps every copy of a repeated function (a header constant's initialiser is there once
per source file), and those are matched by count. The pieces of a function that has a `try` block count
with that function, and code between two functions of one XDK library counts as that library's.

### By area

| Area | Source | State |
|---|---|---|
| idLib (math, strings, containers) | id's Doom 3 code, 54 files | Mostly done, including Venom's XMemAlloc-based heap and its vector-unit math class (`Simd_Xenon.cpp`: 27 functions hand-written in assembly, a few in vector intrinsics that still differ in instruction order). |
| Game (Prey's game code) | Prey SDK, 231 of 231 files | Mostly done or close. |
| Engine: collision, framework, GUIs, bot navigation files | Doom 3 code with Venom's changes, 75 files | Mostly done or close. |
| Engine: renderer | Doom 3 code, 53 of 59 files | Front end done or close. Venom rewrote the drawing back end for D3D9: `tr_backend.cpp`'s state functions (GL_State, GL_Cull, RB_SetDefaultGLState, RB_SetBuffer, ...) are done against Venom's render-state cache; RB_BeginDrawingView, the depth hacks, RB_STD_DrawView and RB_STD_FillDepthBuffer are done too. The shader passes, shadow volumes, light interactions, fog, blend lights and the glow overlay are written; about half of those functions match and the rest are close. |
| Engine: sound | id's Doom 3 sound code, reworked to Venom's XAudio version (`src/venom/vxSound*.cpp`), and two XDK sample classes | Mostly done: the sound system, world, emitters, sample cache, wave files, voice meter and wave bank streaming. The largest mixing and streaming functions still differ. |
| System layer | Doom 3's `win_main`, `win_net`, `win_shared`, `win_cpu`, `win_glimp`, `win_qgl`, `win_input`, as Venom adapted them | Threads, events, timers, networking, debug output, GLimp (through Venom's D3D device), the render log and controller key input done. Left: `main`'s loading-screen handoff. |
| Venom's own code (D3D9, XAudio, pak files, Xbox Live, gamepad) | none | Started: the gamepad's rumble call and the D3D device's state functions (`src/venom/vxRenderDevice.cpp`: render-state cache, clears, scissor, color, projection, texgen, thread ownership, shader and vertex declaration management, texture creation, the dynamic vertex/index/shadow rings, model vertex and index buffers, the light batch queue, resolves, depth ranges), the render settings object, the static model's D3D geometry slots, and the shader loaders behind R_LoadARBProgram). Also the parser's six Venom directives (`#localise`, `#widescreenonly`, `#venom_demo` and their ends), and the start of Xbox Live (`src/venom/vxLive.cpp`: startup, the per-frame update, the bandwidth probe, the system notification handlers, hosting, searching for and joining matches, and most lobby messages), voice chat (`vxVoice.cpp`), the recent-player list (`vxPlayerList.cpp`), downloaded-map mounting (`vxContent.cpp`), with the signed-in user state they report to, the Xbox part of the main frame (autosave to the profile, sign-in changes, accepted invites, a removed controller), and the achievement and multiplayer stats tracker (`src/venom/vxStats.cpp`). Save games, profile settings, video playback and the loading screens are written and mostly match. Left: closing the differences in the main menu's command handler and the largest lobby functions (written, not matching yet) and a few D3D device functions. |

Some of our functions are not in retail at all. Retail was linked with `/OPT:REF`, which drops
unused code, and Venom removed features (render and command demos, AVI capture, master servers).
Removed features stay in the source behind `#ifndef _XENON`.

What is known about the build, and what has been fixed so far, is logged in [PLAN.md](PLAN.md) under "Findings so far". Highlights:

- **Compiler flags:** the Prey SDK's VS2005 Release settings plus `/GL`, without `/EHsc`. Venom built the whole game without C++ unwind semantics; adding them back puts exception frames in thousands of constructors and destructors that retail does not have. The precompiled header is used the way the SDK projects use it (`/Yu`), because it decides the order of global variables.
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

3. **XDK samples.** Prey links two small pieces of Microsoft sample code. Extract `XDK\Source\Samples` from the same installer to `..\xdk2732\samples\XDK\Source\Samples` (or set `PREY360_XDK_SAMPLES`) and run `python tools/xdksamples.py` once. It writes Venom's versions to `build/xdksamples`.

4. **capstone.** `pip install --target ..\pylib capstone`, or set `PYLIB` to where it is installed.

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
| `tools/match.py` | Links objects with `/LTCG` three ways (from `main` with dead code removed, as retail was; keeping everything; with every function exported) and finds each function in the retail `.text`. Writes `config/match_<name>.txt`. |
| `tools/fuzzy.py` | Finds the most similar unclaimed retail function near a file's placed functions. Writes `config/fuzzy_<name>.txt`. |
| `tools/cmp.py` | Shows our function and a retail address side by side. `!` marks real differences, `~` address-only differences. |
| `tools/aligndiff.py` | Compares one function with retail after aligning the instructions, so one extra instruction does not shift the rest. |
| `tools/rdis.py` | Disassembles retail code and shows the strings a function references. |
| `tools/diffpat.py`, `tools/offdelta.py`, `tools/bigoff.py` | Cluster near-miss differences: first differing instructions, struct displacement changes, large (lis/addis) offsets. |
| `tools/layout.py` | Prints MSVC's layout and vtable for a class (`/d1reportSingleClassLayout`). |
| `tools/xref.py` | Finds retail functions that reference a string or an address (vtables, globals). |
| `tools/rtti.py` | Recovers class names and vtables from MSVC RTTI. Writes `config/vtables.txt`; `--compare <link>` lists classes whose slot count differs. |
| `tools/libmatch.py` | Finds XDK library functions in retail from the `.lib` objects and their relocations. Writes `config/libmatch.txt`. |
| `tools/strpair.py` | Pairs unplaced functions with retail functions that reference the same strings, or (for functions Venom changed) the most overlapping strings. |
| `tools/xprop.py` | Places functions through the calls, vtables, data references (globals, strings) and static initializer table of matched code (run by `match.py`). Writes `config/xprop_<name>.txt`; resolved ones become EXACT/MASKED in the match file. |
| `tools/coverage.py` | Splits the retail `.text` into ours (placed), XDK library, paired with one of ours (near miss) and unknown. Writes `config/coverage_<name>.txt`. |
| `tools/audit.py` | Checks what the masked addresses in placed functions point at: the same global offset, constant, string and callee. Writes `config/audit_<name>.txt`. |
| `tools/cvdiff.py` | Lists console variables that are missing, extra or have other defaults than in retail. |
| `tools/worklist.py` | Ranks near misses (call-graph, fuzzy and string pairs) by how many instructions still differ. Writes `config/worklist_<name>.txt`. |
| `tools/quick.py` | Compiles one file without `/GL` and diffs one function against a retail address in about a second. `-` as the file finds its source from `build/link/all.map`. |
| `tools/funcsplice.py` | Puts another version of named functions (for example Doom 3's) behind a preprocessor switch. |
| `tools/dataname.py` | Names retail globals: pairs the data addresses that matched functions use with ours and looks them up in the link map. |
| `tools/guardblock.py` | Wraps every `if` block whose condition mentions a name (for example `writeDemo`) in `#ifndef _XENON`, and lists the uses it could not wrap. |
| `tools/xenonize.py` | Copies a function into an `#ifdef _XENON` version with the OpenGL calls Venom replaced rewritten to the device calls, and lists what is left to port by hand. |
| `tools/hiloref.py` | Lists retail code that builds an address range with `lis` + displacement (finds the users of a global or a struct member at a known address). |
| `tools/callers.py` | Lists the retail functions that call or branch to an address, and data that points at it (vtables, event tables). |
| `tools/vtcmp.py` | Compares every retail vtable with ours slot by slot (through matched function names) to find interfaces whose virtuals moved. |
| `tools/dataorder.py` | Lists source files whose global variables stand in another order than in retail. |
| `tools/orphans.py` | Lists retail functions that nothing calls: helpers of the original source that every caller inlined. |
| `tools/scope.py` | Moves local variables between their block and the top of a function, to fix swapped operands. |
| `tools/fastperm.py` | Compares and searches one function without linking, up to 25 trials a second. |
| `tools/firstdiff.py` | Prints the first differences of each near-miss function in the worklist, to spot shared causes (field offsets, constants, signedness). |
| `tools/commuted.py` | Lists functions that differ from retail only in commutative operand order. They still count as not matching. |
| `tools/constargs.py` | Lists parameters that every caller passes as the same constant: a branch that depends on one is missing from retail but still changes its code. |
| `tools/padscan.py` | Diagnosis: how many more locals would make a function equal. The filler never goes into the source. |
| `tools/literals.py` | Compares every string and float constant that matched functions refer to. Byte comparison masks addresses, so a wrong text would not show there. |
| `tools/inittable.py` | Aligns the static initialisers of both images: which cvars, events and globals exist, in what order, and which files include the game header. |
| `tools/eventtable.py` | Compares every class's event-to-function table with retail's. |
| `tools/frames.py` | Open functions whose stack frame has another size than in retail: a buffer or a variable is wrong. |
| `tools/constpool.py` | Aligns the pooled float constants of both images. |
| `tools/campaign.py` | Tries the declaration variants of `localorder.py` on every near-miss function at once, one variant each per full link. |
| `tools/xdksamples.py` | Copies two sample classes from your XDK and applies Venom's changes to them. |
| `tools/localorder.py` | Tries moving, sharing and splitting local declarations of one function; their order decides the operand order of commutative instructions under LTCG. |
| `tools/minilink.py` | Links only a few objects with LTCG and compares chosen functions. Tests a source change in about 30 seconds; confirm with a full `match.py` run. |
| `tools/permute.py` | Searches for a source form that matches: rewrites one function at random (order, types, expressions, temporaries) and keeps the closest result. |
| `tools/strdiff.py` | For every function paired with retail but not matching, lists the strings only our build or only retail references: where Venom removed code or added its own. |
| `tools/typeinfo.py` | Reads retail's class registration and event tables, which name 2,464 functions with certainty (`config/pins.txt`). |
| `tools/ppcmask.py` | Masks address bits in PowerPC code. The retail dump has no usable relocations. |
| `tools/objorder.py` | Compares the link order of the objects with retail. |
| `tools/dataregion.py` | Lists globals that stand in another place or data region than in retail. |
| `tools/variants.py` | Tries source variants of functions in whole-program links without changing the source files (uses `tools/pv.py`, `tools/near2.py`). |
| `tools/context.py` | Finds a small link that gives the code of the whole program for an open function, so that `variants.quick()` tests a version in seconds. |
| `tools/callargs.py` | Lists what the callers of a retail function pass: a parameter our linker dropped has a caller that passes something else. |
| `tools/exits.py` | Shows how a retail function returns, which tells a direct `return` from a jump to a common one. |
| `tools/hoist.py` | Tries every local declared once at the top of a function or in each block. |
| `tools/orderclimb.py` | Searches for the order of independent statements, for code that fills structures. |
| `tools/swapsig.py` | Counts operands that stand in the other order than in retail. |
| `tools/localshift.py` | Measures how many named locals a function is short of, from the operand order. |
| `tools/fewer.py` | Tries natural rewrites with fewer named values. |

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
