# Tools

Run everything from the repository root, in Git Bash, with `export MSYS2_ARG_CONV_EXCL='*'` set.

## Everyday use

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
python tools/makexex.py image.pe out.xex                                 # pack another image as a runnable XEX
```

`tools/match.py` links the program three ways and looks for every function in retail. The strictest link is the one built like
retail (from `main`, unused code dropped, with the XDK libraries). `config/open.txt` lists what still differs in it;
`tools/real.py` makes that list.

## All tools

| Tool | What it does |
|---|---|
| `cc.py` | Compiles sources with the retail flags into `build/obj/`. |
| `match.py` | Links objects with `/LTCG` three ways (from `main` with dead code removed, as retail was; keeping everything; with every function exported) and finds each function in the retail `.text`. Writes `config/match_<name>.txt`. |
| `missing.py` | How many named values a function lacks, and from where on: extra locals as clones. For measuring only. |
| `clonetest.py` | Tests forms written by hand, or every combination of some changes, as clones in one whole-program link. |
| `cloneclimb.py` | The same with hundreds of candidates per link: each is a further function next to the original. |
| `climb.py` | Climbs from the present source of every open function at once: each whole-program link tests one random candidate of each. |
| `flowmulti.py` | Tries every single control flow rewrite of every open function, all functions in the same whole-program links. |
| `fuzzy.py` | Finds the most similar unclaimed retail function near a file's placed functions. Writes `config/fuzzy_<name>.txt`. |
| `cmp.py` | Shows our function and a retail address side by side. `!` marks real differences, `~` address-only differences. |
| `aligndiff.py` | Compares one function with retail after aligning the instructions, so one extra instruction does not shift the rest. |
| `rdis.py` | Disassembles retail code and shows the strings a function references. |
| `diffpat.py`, `offdelta.py`, `bigoff.py` | Cluster near-miss differences: first differing instructions, struct displacement changes, large (lis/addis) offsets. |
| `layout.py` | Prints MSVC's layout and vtable for a class (`/d1reportSingleClassLayout`). |
| `xref.py` | Finds retail functions that reference a string or an address (vtables, globals). |
| `rtti.py` | Recovers class names and vtables from MSVC RTTI. Writes `config/vtables.txt`; `--compare <link>` lists classes whose slot count differs. |
| `libmatch.py` | Finds XDK library functions in retail from the `.lib` objects and their relocations. Writes `config/libmatch.txt`. |
| `strpair.py` | Pairs unplaced functions with retail functions that reference the same strings, or (for functions Venom changed) the most overlapping strings. |
| `xprop.py` | Places functions through the calls, vtables, data references (globals, strings) and static initializer table of matched code (run by `match.py`). Writes `config/xprop_<name>.txt`; resolved ones become EXACT/MASKED in the match file. |
| `coverage.py` | Splits the retail `.text` into ours (placed), XDK library, paired with one of ours (near miss) and unknown. Writes `config/coverage_<name>.txt`. |
| `audit.py` | Checks what the masked addresses in placed functions point at: the same global offset, constant, string and callee. Writes `config/audit_<name>.txt`. |
| `cvdiff.py` | Lists console variables that are missing, extra or have other defaults than in retail. |
| `worklist.py` | Ranks near misses (call-graph, fuzzy and string pairs) by how many instructions still differ. Writes `config/worklist_<name>.txt`. |
| `quick.py` | Compiles one file without `/GL` and diffs one function against a retail address in about a second. `-` as the file finds its source from `build/link/all.map`. |
| `funcsplice.py` | Puts another version of named functions (for example Doom 3's) behind a preprocessor switch. |
| `dataname.py` | Names retail globals: pairs the data addresses that matched functions use with ours and looks them up in the link map. |
| `guardblock.py` | Wraps every `if` block whose condition mentions a name (for example `writeDemo`) in `#ifndef _XENON`, and lists the uses it could not wrap. |
| `xenonize.py` | Copies a function into an `#ifdef _XENON` version with the OpenGL calls Venom replaced rewritten to the device calls, and lists what is left to port by hand. |
| `hiloref.py` | Lists retail code that builds an address range with `lis` + displacement (finds the users of a global or a struct member at a known address). |
| `callers.py` | Lists the retail functions that call or branch to an address, and data that points at it (vtables, event tables). |
| `vtcmp.py` | Compares every retail vtable with ours slot by slot (through matched function names) to find interfaces whose virtuals moved. |
| `dataorder.py` | Lists source files whose global variables stand in another order than in retail. |
| `orphans.py` | Lists retail functions that nothing calls: helpers of the original source that every caller inlined. |
| `scope.py` | Moves local variables between their block and the top of a function, to fix swapped operands. |
| `fastperm.py` | Compares and searches one function without linking, up to 25 trials a second. |
| `firstdiff.py` | Prints the first differences of each near-miss function in the worklist, to spot shared causes (field offsets, constants, signedness). |
| `commuted.py` | Lists functions that differ from retail only in commutative operand order. They still count as not matching. |
| `constargs.py` | Lists parameters that every caller passes as the same constant: a branch that depends on one is missing from retail but still changes its code. |
| `padscan.py` | Diagnosis: how many more locals would make a function equal. The filler never goes into the source. |
| `literals.py` | Compares every string and float constant that matched functions refer to. Byte comparison masks addresses, so a wrong text would not show there. |
| `inittable.py` | Aligns the static initialisers of both images: which cvars, events and globals exist, in what order, and which files include the game header. |
| `eventtable.py` | Compares every class's event-to-function table with retail's. |
| `frames.py` | Open functions whose stack frame has another size than in retail: a buffer or a variable is wrong. |
| `constpool.py` | Aligns the pooled float constants of both images. |
| `campaign.py` | Tries the declaration variants of `localorder.py` on every near-miss function at once, one variant each per full link. |
| `xdksamples.py` | Copies two sample classes from your XDK and applies Venom's changes to them. |
| `localorder.py` | Tries moving, sharing and splitting local declarations of one function; their order decides the operand order of commutative instructions under LTCG. |
| `minilink.py` | Links only a few objects with LTCG and compares chosen functions. Tests a source change in about 30 seconds; confirm with a full `match.py` run. |
| `permute.py` | Searches for a source form that matches: rewrites one function at random (order, types, expressions, temporaries) and keeps the closest result. |
| `strdiff.py` | For every function paired with retail but not matching, lists the strings only our build or only retail references: where Venom removed code or added its own. |
| `typeinfo.py` | Reads retail's class registration and event tables, which name 2,464 functions with certainty (`config/pins.txt`). |
| `ppcmask.py` | Masks address bits in PowerPC code. The retail dump has no usable relocations. |
| `objorder.py` | Compares the link order of the objects with retail. |
| `dataregion.py` | Lists globals that stand in another place or data region than in retail. |
| `variants.py` | Tries source variants of functions in whole-program links without changing the source files (uses `tools/pv.py`, `near2.py`). |
| `context.py` | Finds a small link that gives the code of the whole program for an open function, so that `variants.quick()` tests a version in seconds. |
| `callargs.py` | Lists what the callers of a retail function pass: a parameter our linker dropped has a caller that passes something else. |
| `exits.py` | Shows how a retail function returns, which tells a direct `return` from a jump to a common one. |
| `hoist.py` | Tries every local declared once at the top of a function or in each block. |
| `orderclimb.py` | Searches for the order of independent statements, for code that fills structures. |
| `swapsig.py` | Counts operands that stand in the other order than in retail. |
| `localshift.py` | Measures how many named locals a function is short of, from the operand order. |
| `fewer.py` | Tries natural rewrites with fewer named values. |
| `callforms.py` | Toggles equivalent call and access forms (`+=` or `.Append()`, `.x` or `[0]`) in open functions and reports what comes closer. |
| `progress.py` | Writes the current numbers into the main README. |
| `headerforms.py` | Toggles `v.x` and `v[0]` in the header functions that an open function inlines. |
| `bench.py` | Full compile and link of a header change in a second working copy, in 2.5 minutes. |
| `datashift.py` | Lists every place where our data stands at another distance than retail's: missing, extra, wrongly sized or misplaced globals. |
| `tools/mentions.py` | Checks a source file against the order of retail's string literals, without compiling. |
| `tools/strorder.py` | The same on a finished link: strings that stand elsewhere, with their source lines. |
| `tools/rdiff.py`, `tools/rstr.py` | Aligns the read-only sections of retail and a link; prints the strings of a stretch. |
| `tools/sidelist.py` | An object's functions in the order of the code section, retail beside ours, with their places in the file. |
| `tools/order06.py` | Functions that stand elsewhere than in the 2006 source; `-w` moves them back. |
| `tools/dropped.py` | Functions retail keeps and our link drops: each is a call that our source lacks. |
| `tools/libcalls.py` | Calls into the XDK's libraries that reach another library object than in retail. |
| `tools/placesearch.py` | Finds the place of misplaced functions by real links, one arrangement per file in each link. |
| `tools/remote.py` | Links on a second machine (Linux with wibo) while it has a free slot; `tools/xdk.py` uses it for all test links. Its docstring says what the machine needs. |
| `tools/pehdr.py` | The PE header and section table of a link beside retail's. |
| `codeshift.py` | The same for the code section: where ours has more or less code than retail between two matched functions. |
| `surplus.py` | Functions of ours that no retail function is paired with. |
| `moves.py` | Functions that stand elsewhere in the code section than in retail, by the function tables alone. |
| `callgraph.py` | The calls before inlining, and the depth that decides the order of code. |
| `runs.py` | Retail's order of one file's functions with the depths our source gives them. |
| `sourceplace.py` | Which misplaced functions need another place in their file (`-w` moves them) and which another call structure. |
| `depths.py` | Functions that stand in another pass than in retail, shallowest first. |
| `leaforder.py` | Functions at another place of their file than in retail, leaf functions included (`-w` moves them). |
| `copyorder.py` | Order of the Direct3D header copies in the render device, which shows the order of the file. |
| `liborder.py` | Order of the library objects in the code section, retail against ours. |
| `defsort.py` | Sorts a file's definitions by retail's addresses. |
| `valueflow.py` | Follows values through an open function and prints the instructions that use another value than in retail: real differences that the score counts as registers. |
| `miniclones.py` | Module: hundreds of candidates of one function as clones in its small link. |
| `calleeclimb.py` | Climbs on an open function together with the inline functions it takes in; each candidate has its own copies of them. |
| `shiftmap.py` | Shows by place which differences depend on the number of names before them and which have another cause. |
| `vectorclimb.py` | Searches for the statement order of straight vector code. |
| `dataalign.py` | Walks two blocks of initialised data together, ours and retail's, and prints where the contents part. |
