# Prey (Xbox 360) Decompilation

![matching](https://img.shields.io/badge/matching-63.9%25-brightgreen) ![remaining](https://img.shields.io/badge/remaining-3.3%25-yellow) ![Microsoft libraries](https://img.shields.io/badge/Microsoft%20libraries-32.8%25-lightgrey)

Source code for the Xbox 360 version of **Prey** (Human Head Studios / Venom Games, 2006) that compiles to the same machine code
as the retail game.

It is a work in progress and does not produce a playable game yet.

This is the `xbox360` branch. Other versions: [`mac-1.2`](https://github.com/Zekken01/prey-decomp/tree/mac-1.2) (finished) and
[`windows-1.4`](https://github.com/Zekken01/prey-decomp/tree/windows-1.4).

## Progress

| | Functions | Share of the code |
|---|---|---|
| Matching | 17,601 | 63.9% |
| Not matching yet | 138 | 3.3% |
| Microsoft libraries (nothing to write) | 6,658 | 32.8% |

Without the Microsoft libraries, **95%** of the code matches.

## Requirements

- Windows 10 or 11
- Python 3 with [capstone](https://pypi.org/project/capstone/), Git for Windows, 7-Zip
- Your own copy of Prey for Xbox 360
- Xbox 360 XDK 2.0.2732 (`XDKSetupXenon2732.exe`)

No game files or Microsoft files are included.

## Setup

1. Unpack the XDK into `../xdk2732`, next to this repository:

   ```
   7z x -t# XDKSetupXenon2732.exe -oraw
   7z x raw/2.cab "XDK/bin/win32/*" "XDK/include/*" "XDK/lib/xbox/*" -oxdk
   ```

   Also extract `XDK/Source/Samples` to `../xdk2732/samples/XDK/Source/Samples`.

2. Unpack `default.xex` with `tools/xex_unpack.ps1` from [openpr06-x360menu](https://github.com/Zekken01/openpr06-x360menu)
   and save the result as `orig/default.pe`.

3. Prepare the two XDK samples the game uses:

   ```
   python tools/xdksamples.py
   ```

## Build and compare

In Git Bash:

```
export MSYS2_ARG_CONV_EXCL='*'
python tools/cc.py $(cat config/files_idlib.txt config/files_game.txt config/files_engine.txt)
python tools/match.py all build/obj
python tools/coverage.py all
```

The last command prints how much of the retail code matches.

## Folders

| | |
|---|---|
| `src/` | The source code. 360 changes are marked `XENON`. |
| `tools/` | Build and comparison tools, described in [tools/README.md](tools/README.md). |
| `config/` | File lists and match results. |
| [PLAN.md](PLAN.md) | Working notes and findings. |

## Credits

Built on id Software's Doom 3 GPL source, the Prey SDK and the finished decompilation of the Mac
version on [`mac-1.2`](https://github.com/Zekken01/prey-decomp/tree/mac-1.2).
