# Setting up the build

Everything runs on Windows. The commands are for Git Bash, in the repository's folder.

## 1. The XDK

Only the compiler, headers, libraries and samples of the XDK are used; it is unpacked, not installed. In a folder `xdk2732` next
to the repository:

```
7z x -t# XDKSetupXenon2732.exe -oraw
7z x raw/2.cab "XDK/bin/win32/*" "XDK/include/*" "XDK/lib/xbox/*" -oxdk
```

Also extract `XDK/Source/Samples` to `xdk2732/samples/XDK/Source/Samples`. To keep these elsewhere, set `PREY360_XDK` and
`PREY360_XDK_SAMPLES`.

`tools/xdk.py` writes the runtime manifests that the installer would register. Without them `link.exe` stops with an R6034 dialog.

## 2. The original

Unpack `default.xex` with `tools/xex_unpack.ps1` from [openpr06-x360menu](https://github.com/Zekken01/openpr06-x360menu) and save
the result as `orig/default.pe` (SHA-256 `06e4cdfd5adbd3a3…`), or set `PREY360_ORIG`.

## 3. Python

```
pip install capstone
```

## 4. The two XDK samples

```
python tools/xdksamples.py
```

This copies two sample classes from your XDK to `build/xdksamples` and applies Venom's changes.

## 5. Build and compare

```
export MSYS2_ARG_CONV_EXCL='*'
python tools/cc.py $(cat config/files_idlib.txt config/files_game.txt config/files_engine.txt)
python tools/match.py all build/obj
python tools/coverage.py all
```

`MSYS2_ARG_CONV_EXCL` stops Git Bash from turning options such as `/O2` into paths. `match.py` links the program three ways and
looks for every function in the original; `coverage.py` prints the totals. The full run takes 10 to 20 minutes.

The retail-like link, `build/link/all_ref.exe`, is a runnable XEX: the link takes retail's title resource (copied from `orig/default.pe` into `build/xex/`),
version and LAN key through `/XEXCONFIG` (`tools/makexex.py`, `config/xex.xml`). To play it, copy it next to the game's files
(beside `default.xex`, under another name) and open it in an emulator such as Xenia.

## A second machine (optional)

Links take most of the time. A Linux machine with [wibo](https://github.com/decompals/wibo) can run the test links: compile here, link
there, with the same result byte for byte except the time stamp. The docstring of `tools/remote.py` says what it needs.
