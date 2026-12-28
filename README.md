# Prey (2006) decompilation: Xbox 360

C++ source that compiles to the same machine code as **Prey** for the Xbox 360 (Human Head Studios, 2006; ported by Venom Games, linked 8 June 2006).

**In progress.**

| Part of `default.xex` | Functions | Share of the code | State |
|---|---|---|---|
| Game and engine, matching | 17,753 | 66.3% | compiles to the same code |
| Game and engine, not matching yet | 13 | 0.8% | written, some instructions or registers differ; a few small ones are still missing |
| Microsoft's libraries | 6,687 | 32.9% | linked as shipped, nothing to write |

That is **98.7%** of the code there is to write. Everything links into one program, but not all of it stands at the original addresses yet. The result boots in Xenia to the title screen; the menus and levels are not tested yet.

A function counts as matching if its instructions are the same; addresses may still differ until everything is linked in place.

It starts from the finished Mac version 1.2 in [prey-decomp](https://github.com/Zekken01/prey-decomp), the Prey SDK and Doom 3's GPL source.

## Building

You need:

- your own copy of Prey for the Xbox 360: `default.xex`, SHA-256 `d1f0badecb79a1cc…`
- the Xbox 360 XDK 2.0.2732 (`XDKSetupXenon2732.exe`)
- Windows, Git Bash, 7-Zip and Python 3 with [capstone](https://pypi.org/project/capstone/)

[`docs/BUILDING.md`](docs/BUILDING.md) explains the setup. Then build everything and compare it with the original:

```
export MSYS2_ARG_CONV_EXCL='*'
python tools/cc.py $(cat config/files_idlib.txt config/files_game.txt config/files_engine.txt)
python tools/match.py all build/obj
python tools/coverage.py all
```

[`PLAN.md`](PLAN.md) has what is known about the original and what is left. [`tools/README.md`](tools/README.md) describes the tools.

The repository holds source code only: no game data, no original binaries and no Microsoft files.

## Good to know

- The original has no function names. Names come from the Mac version, from the class and event tables in the file, and from its error messages. Names in Venom's own code (`src/venom`) are mostly ours.
- Changes for the Xbox 360 are marked `XENON`. What Venom removed is still in the source, switched off.
- Two small pieces of Microsoft's sample code are part of the game. They are not included; `tools/xdksamples.py` makes them from your XDK.

## Credits

All trademarks and copyrights belong to their owners. This project is not affiliated with or endorsed by any of them.

- **Prey** (2006): Human Head Studios; published by 2K Games and 3D Realms. Xbox 360 version by Venom Games.
- **Prey SDK**: Human Head Studios. Its code is used under the SDK's own licence (`EULA.Development Kit.rtf`). The releases are archived on the [duke4ever Prey files page](https://duke4ever.altervista.org/prey/files.html).
- **Doom 3**: id Software. Its source is released under the [GNU GPL v3](https://www.gnu.org/licenses/gpl-3.0.html) at [github.com/id-Software/DOOM-3](https://github.com/id-Software/DOOM-3).
- **PunkBuster**: Even Balance, Inc.
- **[Ogg Vorbis](https://xiph.org/vorbis/)**: Xiph.Org Foundation.
- **[libjpeg](https://ijg.org/)**: the Independent JPEG Group.
- **[zlib](https://zlib.net/)**: Jean-loup Gailly and Mark Adler.
- **Xbox 360 XDK**: Microsoft.
