# Prey (Xbox 360) decompilation: plan

Status (2026-12-17): toolchain confirmed, idLib builds for Xenon and is being matched.

## Findings so far

- **Flags:** Prey SDK 2005 Release settings match exactly: `/O2 /Ob2 /Oi /Ot /GF /GS- /Gy- /GR` plus `/GL`.
- **One image, no GAME_DLL:** game and engine are linked together. Retail has `TestGameAPI` (only built
  without GAME_DLL), and the engine globals (`common`, `cvarSystem`...) are scattered engine variables, not
  the game DLL's block. Everything is compiled with the same defines (`WIN32 _XBOX _XENON NDEBUG __DOOM__
  HUMANHEAD _DOTNET_2005`). Two clashes the PC never had: `g_printlocations` (defined only for GAME_DLL)
  and two global `Hermite` functions (ui's is made static).
- **No render demos in the session either**, no iTunes, no curl, no editor window messages. idWindow (38
  slots) and idUserInterface (33) have no demo virtuals; idUserInterfaceManager has ten Venom slots
  (14-23) where the demo ones were, one of them a shuttle GUI pool.
- **GUI gamepad support:** idWindow has 14 Venom scripts after HH's four (`onPadEnter`, `onPadExit`,
  `onPadSelect`, `onPadCancel`, `onPadUp/Down/Left/Right`, `onPadOpt1/2`, `onPadShoulderL/R`,
  `onPadTriggerL/R`) and a `delayLoad` window variable. idDeviceContext has 0x28 unknown bytes before
  cursorImages, idUserInterfaceLocal 4 before translation.
- **Venom interface slots** (placeholders `Venom*` until named): idFileSystem 3 after ReadFile, and
  idFileSystemLocal 12 before OpenFileReadFlags (70 slots); idCollisionModelManagerLocal 8 at the end (32);
  idConsole and idCinematic one each at the end; idListGUI two at the end.
- **Sound:** retail's sound world and emitter are Venom's `vxSoundWorld` (32 slots: no demo slots, four
  new at the end) and `vxSoundEmitter` (15: one new at the end).
- **Unknown Venom data:** srfTriangles_t has 0x40 bytes before numIndexes; idCmdSystemLocal 0x10004 bytes
  before textLength (a second command buffer?).
- **Classes with no source yet:** vxSoundSystem, vxSoundWorld, vxSoundEmitter, idAudioHardwareXenon,
  idAudioBufferXenon, idSIMD_Xenon, CVenomPakEntry, CVenomPakTextureEntry, CPeakMeterEffect.
- **idMultiplayerGame** has playerState first and gameState/nextState/pingUpdateTime after it.
  idStr::Cmp/Cmpn/Icmp/Icmpn are byte-identical.
- **LTCG confirmed:** Rich id 114 is "C++ compiled with /GL" (tested). A partial link lets LTCG specialise
  functions for the callers it sees, so `tools/match.py` links twice (plain, and with every function
  exported) and keeps the better result per function.
- **Retail dump:** memory image (sections at their RVA). No usable base relocations, so addresses are
  masked by instruction pattern (`tools/ppcmask.py`).
- **HH switches:** `licensee.h` already has `XENON`, `VENOM`, `GAMEPAD_SUPPORT` ("Turn on at venom").
  On: idCommon gains `SetGamePadRumble`; retail idCommonLocal vtable has 33 slots (no Mac iTunes).
- **Data layout:** `idDrawVert` is 64 bytes (padding float after `color`, the Mac `DRAWVERT_PADDED` idea).
- **No render demos:** `_HH_RENDERDEMO_HACKS` is 0 (renderEntity_s has no `notInRenderDemos`, size 228;
  idRenderModel lacks HH's game-updated-model slots). idRenderWorld has no Start/StopWritingDemo,
  ProcessDemoCommand or DemoSmokeEvent; idRenderModel has no Read/WriteToDemoFile.
- **Venom virtuals:** idRenderWorld gains 3 slots after DrawText, idRenderModel 3 before InitFromFile
  (placeholders `Venom*` until named).
- **refSound_t** is 8 bytes longer (idEntity::physics at 0x2A8). Placeholder ints at the end of
  soundShaderParms_t until the real fields are known.
- **idFile** has no Mac `ReadVec5`/`WriteVec5` (base vtable 43 slots; WriteBool at 0x90).
- **idProgram** limits predate HH's "PCF 5/30/06: Added 20%": MAX_GLOBALS 442368, MAX_FUNCS 3072,
  MAX_STATEMENTS 94208 (retail idGameLocal is 602,904 bytes smaller; `tools/bigoff.py` found it).
- **hhInventory** has no `lastShot[]` ("PATCH 7-27-06"). Retail idPlayer::Save is at 0x82669440,
  Restore at 0x8266EA38; idPlayer field offsets otherwise equal ours.
- **Vector maths on Xenon:** `idVec2/idVec3::Normalize` and `idVec3::NormalizeFast` have no zero-length test;
  `idVec3::LengthFast` is a plain `fsqrts`; `idVec3::FixDegenerateNormal` compares bit patterns in integer
  registers; `idPluecker` products are single precision except `FromLine`/`FromRay`. These inlines sit in
  hundreds of functions, so one wrong test here keeps all of them from matching.
- **Vector-unit inlines:** `idBounds::GetRadius()` and `idBounds::PlaneSide()` use VMX intrinsics in retail. Ours have
  the same size and instructions but a different schedule, so their callers do not match yet.
- **Venom GUI windows:** a time that did not advance restarts `RunTimeEvents`' interval, hidden windows still run
  time events, `SetFocus` runs `onPadExit` and `onPadEnter`, and `delayLoad` windows purge their background image
  after parsing.
- **Saved games:** the card games and `hhControlHand` write whole arrays with `Write`, as the PC code does, not
  field by field as on the Mac.
- **Later patches:** code marked with an HH date after 2006-06-08 (for example the 09/15/06 female multiplayer
  sounds) is not in the 360 build.
- **Branch point:** HH's dated `PCF`/`PATCH` markers newer than Venom's branch are absent. "PCF BG 5/30/06"
  is absent, so the branch predates 5/30/06. The 05/16, 05/17, 05/26 and 05/27
  patches are absent too and the 05/09 to 05/11 ones are there, which puts it in mid May. 103 files carry dated markers (most 4/26-5/26); each needs
  checking against retail (`grep -rnE '(PCF|PATCH)' src`).
- **idStr** has no string block allocator (`FreeData` calls `delete[]`).
- **hhPlayer** has no `lastAccelTime`/`lastAccelFactor` (retail lastAutoLevelTime at 0x298C) and 4 unknown
  bytes between handNext and deathLookAtEntity.
- **idPlayer** has no Venom `iCurrentRumble` (retail Save: cursor 0x2170, oldMouseX 0x2174, tipUp 0x217C).
- **30 Hz:** `USERCMD_HZ` is 30 (retail gameLocal.msec is 33, HH's PCF notes mention 30 Hz fixes).
- **Switches off on Xenon:** `NEW_MESH_TRANSFORM` (idSIMD_Generic has 84 slots), Logitech LCD support
  (idGameLocal has 54 slots; no `LogitechLCDUpdate` string).
- **SIMD:** retail has `idSIMD_Generic` and Venom's `idSIMD_Xenon` ("Altivec (Xenon)"); the latter is new code.
- **Not a source issue:** constant loads sometimes use `lis/addi` + offset vs `lis` + `lfs lo(r)`
  depending on final addresses (LTCG/linker layout); expect these to resolve only in a full link.
- **Build string:** `win-x86`, version `Prey 0.2`, `Jun  8 2006 10:39:11`.
- **Byte order:** idFile's typed float readers/writers (ReadFloat, ReadVec*, ReadMat3, Write*) do not
  swap; idSaveGame still does. Int/short writers store the value before calling LittleLong/LittleShort.
- **More Venom fields (placeholders):** idUserInterfaceManagerLocal +8 before `dc`; idDeclManagerLocal +12
  before `declTypes`; idAsyncServer +4 before `localClientNum`; idImage +0x58 before `imgName`;
  idFileSystemLocal +0x4E7C before `searchPaths` (pak data); idRenderLightLocal +96 after `frustumTris`;
  idUsercmdGenLocal +24 before `gameSensitivityFactor`. idSession has no `renderdemoVersion`.
- **idSys** has no `GetProcessorString` (slot 5 is FPU_GetState); FPU stack checks are gone (no "FPU" strings).
- **Menu button lockout:** the menu "close" command sets a global to 30; `idUsercmdGenLocal::CmdButtons`
  returns early while it counts down.
- **Retail used `/OPT:ICF`:** identical functions share one address (e.g. idList<T*>::DeleteContents).
  `tools/xprop.py` places functions through calls and vtables, which resolves most MULTI rows.
- **No demos on the 360:** 15 demo commands (`recordDemo`, `playDemo`, `timeDemo`, `aviGame`, `writeCmdDemo`, ...)
  and the cvars `com_showDemo`, `com_aviDemo*` are absent. idSessionLocal has no `cmdDemoFile` and no AVI capture
  fields (`latchedTicNumber` etc. sit 0x2C earlier); RunGameTic reads commands only from usercmdGen.
- **idMD5Anim** has 4 more bytes after `ref_count` (hhMD5Anim::start at 0x8C). UNKNOWN field.
- **idRenderEntityLocal** has no HH `callbackChanged`; R_IssueEntityDefCallback clears `archived` as in Doom 3.
- **Network:** `MAX_PACKETLEN` is 1300 (fragment size 1200).
- **hhPlayer::LockWeapon/UnlockWeapon** test `weaponFlags` signed (the Mac build has an unsigned test).
- **idSessionLocal** has 11 more idListGUI pointers after `guiMainMenu_MapList` (statsList1a-1d, 2a-2d,
  lobbyList, scoreList, feedbackList, configured in Init).
- **HH spline/credit windows** test idWinBool members with `== true` (compares with 1); id's own window code
  uses the bool conversion.
- **Venom vtable slots identified:** idListGUI 13/14 (selection index, id count), idConsole 10 (charSetShader),
  idCinematic 6 (file name). idFileSystem 60-67 forward to Venom's BPak manager at `+0x28`.
- **hhGun** has a constructor that clears `enemy` again.
- **MD5 models use Doom 3's mesh code:** idMD5Mesh has `scaledWeights`/`weightIndex` (0x14/0x18) and
  InstantiateDynamicModel is Doom 3's (no fast skinning). Model_md5.cpp has the Doom 3 functions behind
  `#if !NEW_MESH_TRANSFORM` (`tools/funcsplice.py` brings Doom 3 functions back behind a switch).
- **No HH decal recording:** RenderWorld's ProjectDecal* do not write render demos.
- **Back end is Venom's D3D rewrite** with id's names kept (RB_STD_*, R_ARB2_Init, `venprogs/*.vfp`), using
  inline D3D device state. idRenderModel slots 1-3 build and free vertex buffers through Venom's
  idVertexCache, which is also rewritten. MegaTexture is gone.
- **idRenderModelStatic** has 0x54 bytes of Venom vertex buffer data before `surfaces`.
- **idSoundShader** has 0x400 more bytes after `entries` (per-language lists?); idSoundSample differs too.
- **Small chars are 4x8** on the 360 (SMALLCHAR_WIDTH 4, SMALLCHAR_HEIGHT 8).
- **idRenderWorldLocal vtable** (66 slots) is the base's 63 plus DebugScreenRect and the game portal
  handle helpers; no demo virtuals.
- **sys/xenon:** idSysLocal's FPU, memory-lock, call-stack and DLL functions are empty or return 0;
  clock functions are Doom 3's QueryPerformanceCounter versions; OpenURL only prints and queues quit.
- **Venom ported Doom 3's win32 system files** and kept their names: retail's cvar order is sys_local's
  sys_lang, then win_main's Win32Vars_t cvars, then win_net's. win_net.cpp has the WSA error strings and
  idPort, without SOCKS, DNS, the adapter list or net_port. win_shared.cpp's Sys_Milliseconds uses
  GetTickCount. win_cpu.cpp keeps the performance-counter clock; the FPU functions are empty.
- **win_main.cpp on Xenon:** Win32Vars_t (0x82E3C8D0) is Doom 3's without the window, OpenGL and
  DirectInput fields: cpuid at 4, critical sections at 0x14 (0x1C bytes each), glimpRenderThread at
  0x9C, then a Venom pointer at 0xA8 that Sys_Quit frees. It keeps the cvars in_mouse, win_notaskkeys,
  win_xpos/ypos, win_outputDebugString (default 1), win_outputEditString (default 0), win_viewlog,
  win_timerUpdate and win_allowMultipleInstances. The thread and critical section functions are built
  without optimization: the GPL release keeps only the closing `#pragma optimize( "", on )`.
  Sys_Error is empty, Sys_Printf formats into a local buffer and prints nothing, Sys_QueEvent never
  stores the event pointer, Sys_GenerateEvents is only its re-entry guard, the async thread runs on
  hardware thread 3 with a 16 msec wait, Sys_AlreadyRunning uses the mutex name "PREY", and Sys_Init
  starts Venom's Xbox Live code (a singleton at 0x840E4248; `vxLive` is our name for it). `main`
  (0x82743678) takes the arguments after `default.xex"` on the command line and, after
  Sys_StartAsyncThread, waits for Venom's loading thread to release the D3D device (not written yet).
- **Precompiled header:** the projects compile with `/Yu` and no header name, one `.pch` for idLib and one for
  everything else, as in the Prey SDK's project files (`UsePrecompiledHeader="2"`). Everything up to
  `#pragma hdrstop` comes from it. It decides how uninitialised globals are laid out: without it the compiler
  orders them by a hash of their names, with it in reverse order of declaration, as in retail (the `com_`
  counters, the `cm_` lists, the statics of `tr_stencilshadow.cpp`). Code itself does not change. A file with
  more than the common header before the pragma is compiled without it (`tools/cc.py`, `pch_flags`).
- **Initialised globals keep declaration order:** `int x = 0;` and `int x;` end up in different places. The
  allocation attributes in `Heap.cpp` have no initialiser.
- **No `/EHsc`:** idLib, game and engine were all compiled without C++ unwind semantics. With `/EHsc`,
  every function that has to destroy an object on unwind (constructors, destructors, functions with
  idStr locals) gets an unwind frame and a frame pointer in r31. Dropping the flag placed 1,925 more
  functions (25.7% to 36.7% of retail code).
- **No render demos at all:** retail has no session->writeDemo or readDemo tests (FreeLightDef,
  R_FreeEntityDefDerivedData, StartMenu). idSession keeps one demo pointer (subtitles start at 0x10),
  and idSessionLocal has 4 unknown bytes first so its fields stay where they are.
- **One back end:** backEndName_t is { BE_ARB2, BE_BAD } (Clear stores BE_BAD = 1). SetBackEndRenderer
  ignores r_renderer and only takes the ARB2 path; gfxInfo prints only the ARB2 line.
- **hhPlayerVehicleInterface** has two Venom bools after translationAlpha (0x50, 0x51): while the local
  player pilots, in_toggleCrouch is saved and turned off, and ReleaseControl restores it. These were
  the 4 unknown bytes in hhPlayer after vehicleInterfaceLocal.
- **No editors:** `ID_ALLOW_TOOLS` is off on Xenon (idCommonLocal::Quit, InitTool, ActivateTool have no tool code).
- **srfTriangles_t:** R_AllocStaticTriSurf sets the Venom int at 0x68 to 1 after clearing the struct.
- **Back end state (tr_backend.cpp):** Venom's device object keeps a `DWORD renderStates[D3DRS_MAX]` cache
  at 0x634 and sets a D3D render state only when the value changes (the XDK's per-state functions,
  e.g. D3DDevice_SetRenderState_ZFunc). GL_State maps the GLS bits to D3D blend/compare/fill values
  (GLS_SRCBLEND_ONE_MINUS_DST_COLOR becomes D3DBLEND_INVSRCCOLOR, a Venom slip) and turns alpha blending
  off for ONE/ZERO; alpha test is a device flag plus a reference (0..255). GL_Cull stores D3DCULL_CW/CCW
  in the device. tmu_t is 24 bytes. GL_TexEnv stores 4. RB_SetBuffer passes a clear color that is only
  set for the debug clears. RB_CopyRender resolves the frame into a device texture before copying.
  Vertex colors and texgen are vertex shader bool constants (0 and unit + 1).
- **idMath on Xenon:** Fabs is the FPU's fabs, Sqrt is fsqrts and RSqrt is the bare frsqrte estimate
  (InvSqrt keeps id's table). Sin, Cos, SinCos and the 16 bit versions call two out-of-line double
  precision routines (retail 0x8286A008 and 0x82869F38: Cody-Waite reduction by pi and a degree 17
  odd polynomial, constants in a writable table at 0x82997000) instead of the CRT's sin and cos, which
  only xmedia.lib still calls. They are compiled with the program, so the linker knows they keep the
  caller's registers: matching that fixed idAngles::ToMat3 and the debug draw functions. Named
  vxSin/vxCos here (UNVERIFIED).
- **Venom's device object** (0x83C24080): the D3D device at 8, back buffer size at 0x54, a D3DVIEWPORT9
  at 0x5EC (depth range), the render-state cache at 0x634, the last projection at 0x2BE0 (z row flipped;
  the transpose goes to c36-c39), vertex shader bool constants at 0x3E80 (b0 vertex colors, b1+ texture
  coordinate arrays, (unit+1)*4+coord texgen), qglTexCoord2f values at 0x3F80 (c53+unit), the current
  color in c52. A second object at 0x83C23E88 holds settings (fill mode, scissor switch, clear color
  override, the map name). Retail addresses the global instead of `this` in most methods; where values
  are reloaded after stores (EnableTexGen, SetTexCoord) it looks like `this` folded to the global by
  the linker, which a test link without exports did not reproduce. Clear ignores its depth argument
  (always 1), SetStencilFunc its mask (always 255), SetPolygonOffset its factor.
- **Device shaders:** 200 vertex shaders at device+0xC54 and 200 pixel shaders at +0xF74, indexed by
  the material's vertex/fragment program; static setters cache the bound ones in the back end cache
  (+0x50/+0x54, the vertex declaration at +0x58). The fixed-function replacement picks one of two vertex
  shaders by whether texture unit 1 has an image.
- **Libraries:** linking the XDK's LTCG builds (d3d9ltcg.lib and the audio ones) made matching worse,
  since it inlines D3D calls retail keeps as calls: retail linked the ordinary d3d9.lib.
- **idImage:** Venom's 0x58 bytes come first (two D3D textures at 0 and 4, a shared image at 0x4C, a
  share mode at 0x50 — 0 owns its textures, 1 borrows the shared image's — and a share count at 0x54),
  and texnum became a loaded flag at 0x58, so type sits at 0x5C; imgName stays at 0x4C0. PurgeImage,
  EndLevelLoad, Bind and the loaders are Venom rewrites (PurgeImage and EndLevelLoad are written).
  idImageManager: five more image pointers before images (0x6C), no HUMANHEAD TGA lists, a D3D mip
  filter after the min/mag filters and a block from 0x4B8 (EndLevelLoad's loaded count).
- **"this" folded to the global:** where retail addresses the device (or the image manager) through
  a register loaded with the global's address while ignoring `this`, the source names the global
  (`renderDevice.member`) in some of the members (see "Direct member access decides" below); a local pointer
  to it is not needed (SetSamplerStates,
  EnableTexGen, SetTexCoord). idImage::Bind binds through the device cache, keeps the image pointer in
  the tmu fields and sets the image's sampler states (11 per sampler, cached from device+0x2E0).
- **Square root:** idMath::Sqrt is the `__fsqrts` intrinsic, not `sqrtf`: both emit fsqrts, but only
  the intrinsic gives retail's register choice around it (about 50 functions).
- **idSession:** no EmitClientAuth on the 360 (no PunkBuster authorization in ExecuteMapChange), so
  idSessionLocal's own virtuals start at slot 0x84 with ExitMenu.
- **Interfaces (from tools/vtcmp.py):** idRenderSystem has no WriteDemoPics/DrawDemoPics,
  TakeScreenshot or CaptureRenderToFile slots; CropRenderSize always covers the whole back buffer and
  UnCrop is empty. idRenderModel has no demo file slots, and its three Venom virtuals come before the
  destructor (slot 3). The model manager has twelve Venom slots after PrintMemInfo (model count,
  name and model by index, a precache name list at 0x44, ...). Four idFileSystem Venom slots are
  simple accessors (a float at 0xE0, an int table at 0x98).
- **Build number:** save games carry build 95 on the 360 (BUILD_NUMBER), not the PC's 116.
- **idFileSystem:** no background download thread; its slot (56) returns fs_basepath.
- **Dynamic buffers:** the device keeps four rings of D3D buffers (64-byte vertices at 0xC8,
  indexes at 0x110, batch indexes at 0x17C, 16-byte shadow vertices at 0x1EC), each with a block of
  size, mapped pointer, peak, percent used, lock flag, current buffer and buffer count (0x254, 0x278,
  0x29C, 0x2C0). BeginFrame maps them (LockDynamicBuffers); EndFrame unmaps them, copies the queued
  index batches into the batch ring and moves every ring on (UnlockDynamicBuffers, FlushIndexBatches).
- **Renderer console commands:** no MakeMegaTexture, screenshot, pbuffershot, pbufferinit, envshot,
  benchmark or vid_restart; gfxInfo has no CPU line or swap interval. R_PerformanceCounters first
  copies tr.pc.c_viewLights into the render settings.
- **Main menu commands (to do):** retail HandleMainMenuCommands is 34.7 KB against our 15.9 KB:
  about 200 Venom commands (venom_LiveLobbyCreate, venom_refreshLANServers, venom_setupScoreboard,
  venom_startLoadStats, venom_displayMarketplace, profile and storage device handling, ...).
- **No in-game profiler:** retail has no Prof_ commands and no profile scope names, so the 360 was
  built with INGAME_PROFILER_ENABLED 0 (the debugger stays). The PROFILE_SCOPE calls in the game
  code cost about 50 functions until this was switched off.
- **No tools or test commands:** idCommonLocal::InitCommands has no dmap, renderbump, runAAS,
  runAASDir, runReach, roq, testSIMD, setMachineSpec or execImageQuality; the game has no
  exportmodels, reexportmodels or playTime; testVideo is an empty function.
- **Script variables:** idScriptVariable::LinkTo keeps id's "Missing '%s' field in script object
  '%s'" error on the 360 (the Mac build dropped it).
- **Small Venom additions:** the rifle zoom overlay gets "makeWidescreen" instead of "zoomIn" when
  r_aspectRatio is set; view auto-levelling only runs with the ui_autoCentre option and never in
  multiplayer; with s_DisableSound set, the async tic skips the sound update and the session never
  changes the playing sound world; the loading music is always Venom_LoadLoop.
- **To do:** hhWeaponFireController::DetermineAimAxis has a large aim assist block (ui_aimAssist,
  single player only, not on the spherebrain map). The file system constructor names a Venom pak
  object "FrontEnd" at +0x28 with its own constructor (0x827BE230): part of the BPak work.
- **No in-game debugger either:** INGAME_DEBUGGER_ENABLED is 0 on the 360 (hhGameLocal::Shutdown is a
  bare jump to idGameLocal::Shutdown, and none of the debugger gui strings exist).
- **Empty on the 360:** idConsoleLocal::Draw (the console is never drawn) and
  idFileSystemLocal::BackgroundDownload.
- **Build stamps:** retail was compiled on Jun 8 2006; Common.cpp at 10:39:11, SysCvar.cpp at
  10:38:22. The source pins those strings for _XENON instead of __DATE__ and __TIME__.
- **Smaller differences:** no jpeg loader (R_LoadImage only renames to .jpg); BuildOSPath keeps
  id's "Non-portable" warning; memStats prints physical and virtual memory (repeating the physical
  total); devmap switches developer back off and sets si_gameType to singleplayer; hhPlayer save
  games end with the four QuickWeaponCVar values.
- **Multiplayer:** Precache also loads the player models and skins that downloaded content names
  (0x829BDE80), and its callers test isMultiplayer. Vote strings are not localized. The `wins` count
  holds deaths ("%s_deaths"). Players join the team the lobby gave them. A new game state after the
  scores (WAITLOBBY) hands them to the Live class, ends the match and returns to the lobby.
- **Cvars:** `tools/cvdiff.py` compared every static idCVar of both images. Venom added 25 (pad
  layouts, autosave, aim assist, match filters, pak logging) and changed about 20 defaults (network
  rates and timeouts, r_gamma and r_brightness 1.2, r_offsetunits -1800, g_balanceTDM 0). About 30 PC
  renderer cvars and the five net_master cvars are gone; their users still need checking.
- **Pad menu commands:** HandleGuiCommands has nine Venom commands (venom_changePadConfig,
  venom_remapPad, venom_ScalePadAccel, ...). The pad layout tables at 0x829949D0 are shared with
  HandleMainMenuCommands.
- **idSessionLocal::Frame** never waits for a tic and draws no mouse cursor; ven_maxLogicUpdates caps
  the game tics of one frame.
- **Venom texture names:** compressed images are .gbg files under gbg/. An addnormals program with
  a heightmap is named after its first image under gbg/addnormals/; other programs lose a leading
  base/ and keep up to 16 directory levels (a test meant to add levels before digits can never pass).
- **Map screenshots:** idFileSystem::FindMapScreenshot is id's three-argument version again, with
  guis/assets/splash/ paths and guis/assets/splash/pdtempa as the fallback.
- **Smaller:** renderSystem Init builds no gamma tables; image purging checks the D3D texture flag;
  idCommonLocal::VPrintf makes an unused copy of the format with the warning colours stripped.
- idSIMD::InitProcessor always creates idSIMD_Xenon. Sound shaders have the extra keywords permanent,
  streaming, pitchMin and pitchMax, and .xma/.xwb files.
- **To do:** idAsyncServer::BeginLocalClient first calls a method (0x827CD9E8) on a Venom Live singleton
  (getter 0x827D4490).
- **Frame timings:** Venom keeps an array of millisecond timings at 0x82A3B3A0: [1] back end,
  [2] front end, [3] game frame as of the last draw, [4] last game tic, [5] GenerateAllInteractions,
  [6] the model purge at level end. [0] is written by an unidentified function (0x8274F2D0).
- **Level loads:** idImageManager::BeginLevelLoad only sets insideLevelLoad, and
  idRenderModelManagerLocal::EndLevelLoad finishes by calling model manager slot 26, which purges and
  deletes every model whose 0x54 flag is clear (the flag slot 27 sets). Session::UnloadMap no longer
  stops demo playback: retail has no demo playback at all.
- **Model manager:** BeginLevelLoad frees unflagged models through slot 26 (argument true) before
  setting insideLevelLoad; EndLevelLoad has no purge pass, no tri-surf purge and no pacifier updates.
  The default, beam and sprite models are flagged to stay (0x54), and the beam and sprite
  constructors set the int at 0x50 (0x40 and 0x1000). AddModel calls model slot 0 and, outside a
  level load, adds the name to the precache list; RemoveModel calls model slot 1; ReloadModels
  calls slots 1 and 0 during a level load.
- **D3D geometry:** each surface (srfTriangles_t at 0x2C) and each static model (at 0x04) carries
  Venom's geometry block: a vertex stream (buffer, first vertex, count, bytes, loaded, stride) and an
  index stream (buffer, base vertex, start, count, primitive count, index size, bytes, loaded). The
  dynamic ring entries use the same two layouts. Model slot 0 builds one vertex and one index buffer
  for the whole model (16-bit indexes unless there are more than 65536), slot 1 frees them, slot 2
  copies the surfaces into the dynamic rings instead. The vertex ring is 8-byte aligned (retail
  clears it with 8-byte stores); the shadow ring is not.
- **Render settings:** the object at 0x83C23E88 has nine idStr members (0xA4 to 0x1CC; 0x184 holds
  the map name tested for game/feedingtowerb). Its constructor and destructor are out of line, with
  `this` folded to the global by LTCG, and it is defined next to renderDevice in the device file.
- **Out-of-line copies:** retail keeps device methods that LTCG inlined into every caller (the
  viewport and depth-range setters have no callers left), so they are written as real methods.
- **Parser directives:** Venom added six to idParser::ReadDirective, each with its own handler
  and indent type: `#localise N` ... `#unlocalise` (kept when N is idSessionLocal's language
  word at 0xBC), `#widescreenonly` ... `#endwidescreenonly` (kept when r_aspectRatio is set) and
  `#venom_demo N` ... `#venom_demoend` (kept when N is 0; the error text calls it `#demoversion`).
  The two value readers read the rest of the line; the last name or number decides. `#include`
  of a path containing `\script/script/` goes to the base path from idFileSystem slot 56.
- **idSession layout:** retail idSession has no demo pointer at all: its destructor puts the
  subtitles at 0x0C, so the Xenon fields at 0xBC and 0xC0 belong to idSessionLocal. The demo
  playback functions still compile against a static `readDemo` (TODO: guard them out; none is
  in retail). r_demoInteractionHack and the render-demo branches of the light code are gone.
- **Shaders:** R_LoadARBProgram loads `venprogs/<name>` through two device loaders that assemble
  the source with D3DXAssembleShader (defines at device 0x440 and 0x4C8) and create the shader
  into the device's arrays; the program table names .vsh/.psh files, has no R200 program and
  adds `Shadow.psh` under the R200 program's number (FPROG_STENCIL_SHADOW). progDef_t has the
  shader pointer at +8.
- **Images and GUIs:** idImageManager::Init has no `_menushot`; it loads and keeps the four
  loading/startup screen images. AddRenderGui sends `guis/nodraw_script1.gui` and
  `guis/vehicles/shuttle1.gui` to the ui manager's shuttle GUI slot; Reload skips the shuttle GUI
  and sets a flag (0x82E81F1F) that HandleNamedEvent and two other functions test.
- **vxLive:** the Live object (0x840E4248, 0x2040 bytes) has the title XNADDR at 0, three idPorts
  at 0xA8, sockets at 0x130/0x180, four lists at 0x1C90, WSADATA at 0x1DE0 and the XNotify listener
  at 0x1F70. Init, RunFrame (idAsyncNetwork::RunFrame calls it before the client and server, which
  now run in critical section two) and the bandwidth probe (XNetQosServiceLookup every two minutes
  while signed in, kept as a level 2..8) are written. The notification pump (0x827D7380, XNotifyGetNext)
  writes a second Venom global at 0x836D7F18: a sign-in state object (gamertag idStr at 0, sign-in
  state at 0x28, flags for the system UI, Live connection, invites and storage changes; constructor
  0x82809778, sign-in update 0x8280C3C0). At 0x836D7FB8 sits a third object used by the poker and
  blackjack games, god mode, the level end and the multiplayer death messages (achievements or
  stats; constructor 0x827F1488, a list at 0xAF0). Neither is written yet.
- **Link order:** retail's static initializer table lists each folder's files sorted without
  case (CmdSystem, Common, Console, CVarSystem), as a Visual Studio project orders them; tools/match.py
  now links in that order, which lets tools/xprop.py align the tables (+50 initializers).
- **Frame:** Venom's Xbox block sits in idCommonLocal::Frame after the network frame (Common.cpp
  includes Game_local.h: its two header constants start Common's initializer block in retail).
  It handles the autosave (written to the profile's XPROFILE_TITLE_SPECIFIC1 through
  xenonSaveGame, a 0x7CC0-byte global right after sessLocal), sign-in changes, accepted invites
  and a removed controller, and sets xenonMenuReason (0x829B8EE0) before opening the start menu.
  Frame is written but still differs in register use (2192 bytes retail, 1956 ours).
  What Frame writes to the profile is the options profile (idSessionLocal::WriteProfileSettings,
  version 6: model, pad layout, toggles, look speeds, volumes, brightness, gamma, subtitles) plus
  0x5C bytes of a Venom stats object (xenonStats, 0x836D7FB8, at least 0x18A6 bytes; its
  since written as vxStats). Written, but it differs in register choice only.
- **vxStats:** Venom's achievement and MP stats tracker (src/venom/vxStats.cpp): 44 achievement
  slots with their XUSER_ACHIEVEMENT and XOVERLAPPED arrays (writes retried by RetryAchievements),
  an idHashTable of 0x4C-byte stat entries, the profile-saved block, and two empty console
  commands (TriggerAllAchievements, ListMPStats). Reset differs in scheduling only.
- **version:** retail inlines version_s's sprintf into its initializer ("Prey 0.2", build 95,
  "win-x86", Jun  8 2006 10:39:11); ours calls the constructor.
- **Pak loader:** idFileSystemLocal holds Venom's pak object (vxPak, 0x4E58 bytes) at 0x28, right
  after a path string at 0x04 ("FrontEnd" by default); virtual slots 57 and 60-65 forward to it.
  Its code is 0x827BDF88-0x827CBB1C (vxPak.cpp). Each map ships as <map>.BPak0..3; vxPak keeps one
  list of open files per BPak index. BuildMapList (0x827C0F98) is a fixed table of the 34 maps and
  the paks each loads (multiplayer maps add Multiplayer\MPCommon.BPak0..3). The ven_UseBinPaks cvar
  switches the loader on. Matching: the pak file object (CVenomPakEntry: buffer, copy, constructor and
  destructor), closing files, the duplicate check, map entries, the content-device check, the
  text helpers (line, quoted string, integer line), the loading-screen pak. Retail calls Mem_Free
  through delete[], which LTCG leaves out of line; a direct Mem_Free call gets inlined.
  File categories come from the extension (GetFileCategory): 1 textures, 2 models, skins,
  particles and collision, 3 sound, 0 the rest. A .BPakN file starts with the line
  "VENOMBINPAK1.0", then three ints (data offset, file count, unused), then per file a name
  line and three integer lines (size, offset, a count). LoadPak0..3 read them; LoadPak2 also
  hands textures to the image manager (PrecacheImage, which reads image parameters past the
  end of the 0x40-byte CVenomPakEntry). The loaders are 4 bytes off retail: retail keeps the
  header pointer steps as separate adds.
  FindFile looks a name up in the open pak sets. With ven_AllowPakSingleFileReads set it
  falls back to ReadSingleFile, which reads just one entry out of guis.bpak0 or
  FrontEndIndividual.bpak1/3 by scanning the pak index. vxPak::Init opens the always-loaded
  paks (guis, loadingkit, misc) and then the FrontEnd map; EnumerateContent starts the
  XContent enumeration of marketplace content. FindFile, ReadSingleFile and Init match apart
  from register-order noise in inlined idStr compares. vxPak::FindFile returns a findFile_t.
  idFileSystemLocal::FindFile and OpenFileRead go through the pak when ven_UseBinPaks is set;
  OpenFileRead hands back an idFile_Memory copy of the pak entry and drops the entry once its
  reference count (CVenomPakEntry 0x38, unsigned) reaches zero. With ven_CreateBinPaks set and
  paks off, each opened file is recorded so the pak builder can list it. ReadFile and
  ListOSFiles (through vxPak::ListFiles) use the paks the same way.
- cmp.py on a function the export-all link keeps separate can show a wrong size. Compare
  against the plain link instead: `python tools/cmp.py all_plain <symbol> <VA>`.
- A file-scope `static` variable changes register order wherever a function that uses it is
  inlined. Mem_SetAttributes' flag had to be function-local: 18 functions matched from that.
- idFileSystemLocal::Init matches: fs_basepath, fs_savepath and fs_cdpath default to one global
  idStr, "d:\\"; after Startup it calls vxPak::Init and sets renderSettings.mapName to
  "game/FrontEnd". Slot 68 is StartBackgroundDownloadThread, empty.
- vxPak::Open is written: it adds up the file sizes of a map's paks, then loads categories 0, 1, 3
  and 2 in that order. Not matching yet: retail keeps the constructor of a local idStr[4] as a
  loop and ours unrolls it.
- Dead code must be removed before code generation. A function that nothing calls has unknown
  arguments, and that stops LTCG from folding constants into everything it calls. match.py now
  makes a third link from `main` with /OPT:REF, as retail was linked (`<name>_ref`): 175 more
  functions matched from that alone.
- Networking: protocol 3.40, 32 server pings at once, 1000-byte UDP messages, sockets of type
  IPPROTO_VDP on request (idPort::useVDP), no name lookups, no pure-server checks, no
  PunkBuster fields. The client and server report to vxLive (SetClientNum, ClientHeard,
  StartSession, EndSession) and award achievement 21 after ten finished matches.
- Audit (tools/audit.py): masking hides offsets into globals, constants, strings and callees.
  54 of 13,375 placed functions point at something else; most are identical template instances
  or classes whose names are swapped with each other. Real errors it found, now fixed: the
  default sound definition ("_default.wav", ".xma" extension) and the argument types of
  launchMissiles and addToAltClip. Still open: idAsyncServer's client array (retail 47,848
  bytes smaller by SendReliableGameMessage) and gameLocal offsets in Event_FindReaction and
  hhWeaponSoulStripper::WriteToSnapshot.
- idPort is 0x28 bytes (unknown word at 0x24). idServerScan has no deferred GUI refresh fields,
  and idAsyncClient::RunFrame does not handle downloads.
- vxSin matches with the __frnd intrinsic. vxCos is one instruction off: retail stores the
  quotient through a materialized address, which costs it r7. Callers that keep a value across
  sine/cosine calls therefore use r6 in retail and r7 in ours; about ten near misses wait on it.
- **vxStats is written in full** (names UNVERIFIED) and all but Reset match. The game calls it from
  hhPoker::EvaluateHand and hhBlackJack::AssessScores (250 credits), hhArcadeGame (15,000 points),
  hhTarget_EndLevel (LevelCompleted), InitFromNewMap and InitFromSaveGame (LevelStarted), and
  idMultiplayerGame::PrintDeathMessageEvent (kills, deaths, suicides, team kills, weapon kills).
  Reset only differs in the order of three stores.
- **Source shapes that change the compiled code** (each confirmed on a matching function):
  - A loop over a constant table with an unsigned counter (`i < sizeof( t ) / sizeof( t[0] )`)
    compares the counter; a signed counter makes the compiler compare the end pointer instead.
  - Separate early-return `if`s that call the same function share one block in the middle;
    `a || b || c` puts the shared block at the end of the function.
  - Nested `if ( n >= 50 ) { if ( n >= 125 ) {` differs from an else-if chain.
  - `HRESULT r = f(); if ( r != S_OK )` compares signed (`cmpwi`), not unsigned.
  - An early `if ( !c ) { ...; continue; }` in a loop lets the compiler merge identical call tails.
  - `if ( c ) f( x, 0 ); else f( x, 1 );` merges the calls after a branch; a ternary argument gives
    `cntlzw` instead.
  - `(bool)( ( buttons & mask ) != 0 )` gives retail's two instructions (`rlwinm`, `clrlwi 0x1f`);
    without the cast the compiler folds them into one.
  - Scaling a value in place (`length *= 32767.0f;`) lets two float-to-short conversions share one
    stack temporary; repeating the product in each expression uses two.
  - `memset( &word, 0, sizeof( word ) )` keeps the store and reloads the value.
  - File statics of one module are addressed from one base register; plain globals get their own
    `lis`/`addi`.
  - `cntlzw`/`xori`/`cmplwi` in a condition is `idCVar::GetBool`; a plain `cmpwi x, 0` is `GetInteger`.
  - `a * ( b * c * d )` and `b * c * d * a` order the multiplies differently: AdjustAngles needs
    `in_yawSpeed.GetFloat() * ( speed * gameSensitivityFactor * ButtonState( UB_RIGHT ) )`.
  - Code written out in the caller, sharing its loop variable, can match where a `__forceinline`
    helper does not.
- **vxGamepad::SetRumble** is inlined at some retail call sites (MapShutdown, session Shutdown,
  MotionBlurVision, the wrench's DamageEntityHit) and called at eight others (`bl 0x82744D70`).
- **Sticks and quick weapons:** the usercmd generator is Venom's: the sticks are read at the end of
  Keyboard, look and move curves come from the `ven_AxisLook*`/`ven_AxisMove*` cvars, and the D-pad picks
  or stores (held half a second) the four quick weapons in `QuickWeaponCVar0`-`3` inside MakeCurrent.
- config/files_*.txt must have LF endings; cc.py now strips stray carriage returns and stops
  on a missing source.
- Functions that differ only in the operand order of indexed loads, stores and adds
  (tools/commuted.py): the order follows the numbers LTCG gives a function's locals, so where a variable
  is declared decides it: one `DWORD result;` shared by two calls, `CVenomPakEntry *file;` at the top with
  `for ( int i` in each loop. Unused locals change nothing. tools/localorder.py searches such changes.
  Member accesses the compiler removes do count: LTCG numbers their addresses before dropping them.
  `tools/localorder.py -r` tries such statements as a diagnosis only. They must not go into the source: a filler that
  makes the numbers come out right is not a match. `CVenomPakEntry::SetName` had three (`XENON_REMOVED`, `x = x`) from
  2026-12-21 to 2026-12-24 and was counted as equal because of them. They are removed and the function is open again.
  `SetName` and `SetPath` both become equal with the same three dead reads, so retail has something there that both share;
  a common inlined helper for lower case and backslashes is not it (7 forms tried).
  Close: BuildMapList (operand order in the inlined idList::Append), the
  per-set flag pass, the wide-string converter. The vxPak constructor goes through stack temporaries
  in retail and is parked.
- **Allocator:** Mem_SetAttributes copies each attribute struct into its DWORD with memcpy, right after filling
  it. An assignment gives the same code out of line but other code wherever it is inlined in a loop, and callers
  then keep address-taken locals in registers across the call. This one detail held 34 functions.
- **Parked:** idWindow::HandleEvent keeps a recursion depth counter (0x82E82034) decremented at
  every return and clears the GUI's returnCmd on the first call into a main menu GUI.
- **Small Venom edits:** idPush::DiscardEntities tests contents signed (the Mac build is unsigned);
  the view overlay is drawn with unflipped texture coordinates (0, 0, 1, 1); idClip's sector
  UpdateDynamicContents gathers the contents in a local. Venom's renderer cvars ven_fastDrawElements,
  ven_imageDimensionMask and ven_currentImage are defined in the device file.
- **Removed on the 360:** RB_RenderDebugTools is not called from RB_STD_DrawView; Sys_Sleep only yields
  (Sleep(0)).
- **idImage** starts with 0x5C bytes of Venom texture data (D3D textures at 0 and 4, a loaded flag at 9,
  a shared-texture entry at 0x4C with counts at 0x50/0x54); `type` is at 0x5C, `partialImage` at 0x68.
  PurgeImage and Bind are Venom rewrites. Not written yet.
- **Smaller layout fixes:** idCmdSystemLocal's extra 0x10004 bytes come first (commands at 0x10008);
  idSliderWindow has Venom's `venomStyle` flag (2-pixel thumb, no material); FatalError starts with
  DebugBreak().
- **GLimp and input on Xenon:** win_glimp.cpp keeps GLimp_Init/Shutdown/SwapBuffers but they start, stop
  and present through Venom's D3D back end (one global object at 0x83C24080, `vxRenderDevice` is our
  name). GLimp_SwapBuffers and UpdateScreen do nothing while the device's flag at 0x41 or the
  loading-thread flag (0x82E81DE6) is set. win_qgl.cpp has only GLimp_EnableLogging (the render log).
  win_input.cpp reads XInput keystrokes through Venom's gamepad object (win32.gamepad, 0x17C bytes);
  IN_XenonMapKey maps chatpad/keyboard virtual keys (letters lower-cased, VK_OEM_3 and numpad 0 both
  give 0xAF, the console key). Sys_InitScanTable only defaults sys_lang to "english".
- **R_InitOpenGL on Xenon:** glConfig strings are "vendor BOLLOX" and so on; R_CheckPortableExtensions
  fills fixed values (4096 textures, 16x anisotropy, ARB VBO/VP/FP on); only the ARB2 path is set up;
  no R_SetColorMappings. r_vidModes has the PC's 17 modes and no custom mode.
- **Vertex cache:** vertCache_t has no `vbo`; Alloc keeps no data (virtMem NULL), AllocFrameTemp copies
  nothing, nothing binds buffers. Venom's back end keeps its own vertex buffers.
- **Rumble:** `common->SetGamePadRumble( effect, priority )` (Venom gamepad, effect 0 stops). The
  `playRumble`/`stopRumble` events take a priority; hhPlayer stops rumble on spawn, death, kill and both
  spirit walk transitions (9999), idPlayer::Spectate (99999), death messages for the local player (99).
- **Common cvars:** Venom's g_VenomInputLatched and g_VenomInputControllerID replace com_imageQuality
  (whose users are not checked yet); com_showCopyright is new; com_asyncSound defaults to 1 and is not
  read-only; no PunkBuster.
- **Loading screen:** InitRenderSystem sets the device's present flag and starts Venom's loading-screen
  thread (legal screens per sys_lang) instead of PrintLoadingMessage. PacifierUpdate is Venom's: it runs
  whole frames (session->Frame, UpdateScreen) for a second plus ten more.
- **Heap:** on Xenon Mem_Alloc/Mem_Free/Mem_Alloc16/Mem_Free16 call XMemAlloc/XMemFree with two
  attribute words (read/write heap memory, default alignment) set up once by Mem_SetAttributes
  (0x828AF558). They are plain globals, not file statics. id's idHeap is still built and Mem_Init
  still creates one. Mem_ClearedAlloc clears with memset (XMemSet) instead of SIMDProcessor->Memset.
- **Sound** is Venom's `vxSoundSystem`/`vxSoundWorld`/`vxSoundEmitter` (RTTI names), built from id's
  snd_world/snd_emitter logic with XAudio voices (channel struct 0x1C8 bytes, 8 per emitter).
- **Xbox Live lobby (src/venom/vxLive.cpp, names mostly ours):** the host listens on two UDP ports and
  the client on a third. Messages start with a text tag: `LC` join request, `LCR` join answer, `HB` the
  host's once-a-second state (settings, players, game session), `HBR` a client's answer, `GETI` asks for a
  player's address, `SLQ` system link search, and `QUIT`, `SQUIT` (build mismatch), `RSQUIT` (ranked match
  running), `SFULL`. Two XSessions exist: the lobby's (0x180) and the game's (0x130).
- **Library code twice:** d3dx9 and xgraphics both contain the shader compiler, so functions found at two
  addresses are placed by link order (tools/libmatch.py). 32% of .text is XDK code.
- **Player lists:** vxPlayerList (0x836D7528, 20 players for the gamer-card list) and the hosts of the
  matches found (0x836D7E20) are separate globals. vxVoice wraps XHV. vxContent mounts downloaded maps.
- **LTCG source-form lessons:** extra parentheses change the order of float multiplies; the order of case
  labels is the order of the blocks; a signed counter gives an end-pointer loop and an unsigned one a
  count-down loop; `return x == 2` has no trailing `clrlwi` when the function returns int; a condition
  stored in a bool before use is computed at the store; a message local declared after an early return
  merges its constructor with Init.
- **More source-form lessons:** in a loop that stores two arrays, writing the lower one first gives retail's
  base register; `extsb` sits at the definition for a `char` local and at the call for an int cast to char;
  `a == b[i]` and `b[i] == a` differ in the compare's operand order; struct assignment calls memcpy while
  memcpy of an aligned type is an inline word loop. Vector code matches when each pass is separate (all
  products, then all splats, then all sums) and when both lengths are computed before either is used.
- **Link order decides code:** retail linked idLib, cm, framework, async, the AAS file code, renderer, sys,
  ui, game, Prey and sound in that order, each folder alphabetical (tools/match.py, link_key). LTCG lays code
  and constants out backwards from it and takes the first `static const float` equal to 1.0f it meets for
  every literal 1.0f. In retail that is CLIPPED_RANGE in the XDK's PeakMeterEffect.h, which sits right before
  the game's constants, so most functions reach 0.0f, 0.5f and 2.0f from the same base register. Linking in
  retail's order gained about 950 functions.
- **idSIMD_Xenon** (0x8286A0D8-0x8287B5E0, vtable 0x820750FC, GetName "Altivec (Xenon)") is Venom's copy of
  id's generic SIMD code. 27 of its methods do arithmetic in `bdnz` loops, which the compiler emitted only for
  plain copies and fills in every function matched so far, and one runs off its end into the next, so
  they are taken to be hand-written assembly and are transcribed as `__declspec( naked )` functions. Others use
  vector intrinsics. The base class holds 13 vector constants at 0x10-0xDF that the constructor sets.
  Close: BlendJoints, NormalizeTangents (one register copy), TransformJoints, DeriveTangents.
- **Mini links mislead** when a callee is missing (nothing is known about memory after the call), when a
  global is constant in the linked set, or when a switch only sees some of its callers' constants.
- **Opaque callees are assembly:** when retail's callers save everything around a small leaf function and
  never inline it, the leaf is inline assembly; the linker knows nothing about its registers.
  `idClip::UpdateDynamicContents( clipSector_t * )` is one. No pragma or `noinline` reproduces that.
- **sin and cos:** game code calls Venom's `vxSin`/`vxCos` for every plain `sin( x )`/`cos( x )` (macros in Math.h).
  Only XDK code uses the CRT versions.
- **Memory helpers:** copying an `idDrawVert` is an `operator=` around `XMemCpy`, `idStr::Copynz` is `XMemSet` and
  `strcpy`, `Mem_ClearedAlloc` is `XMemAlloc` and `XMemSet`. Vertex colors are stored in reverse byte order.
- **String pool:** every `idStrPool` function takes one global critical section (0x82E3C8A8, created first in `main`),
  and lookups skip NULL entries. `idDict` inlines all of it.
- **Main decomp sync:** source merged with prey-decomp `75e087d` (2026-12-22, all 7,688 functions of the Mac build match) by
  three-way merge against the previous sync point. Where a Mac function already matched here in another form, or the
  2006 change only moves code, the 360 form stays; single idioms are ported to open functions instead. Mac-only forms that differ from retail stay behind `#ifdef _XENON`.

## Target

| Item | Value | Source |
|---|---|---|
| Binary | `default.xex` (10.5 MB), Venom Games port | retail disc dump |
| Decrypted PE | `default.pe` (35 MB) | `tools/xex_unpack.ps1` in [openpr06-x360menu](https://github.com/Zekken01/openpr06-x360menu) |
| Original PE name | `PreyFinal XENON Release.pe` | XEX header 0x183FF |
| PDB path | `d:\Prey\Sourcecode\Final XENON Release\XENON Prey.pdb` | RSDS (PDB itself not available) |
| Link time | 2006-06-08 09:45:06 UTC (`__DATE__` string "Jun  8 2006") | PE header |
| XDK | 2.0.2732.64 (April 2006, `d:\xenon\apr06`) for all 11 static libs | XEX header 0x200FF |
| Compiler | MSVC 14.00.2712 for PowerPC, linker 8.0 | Rich header, build 2712 throughout |
| Image base / entry | 0x82000000 / 0x8230F280 | XEX header |
| Functions | 16,362 (`.pdata`), 8.1 MB of code | `.text` 0x82120000, 0x81EB24 bytes |
| RTTI | 596 `.?AV` type names (vtables and class names recoverable) | strings |

One executable: engine and game are linked together (no game DLL as on PC/Mac).

## Toolchain: confirmed

`XDKSetupXenon2732.exe` holds the exact compiler. Its `cl.exe` reports
`Version 14.00.2712 for PowerPC`, the same build as every Rich-header entry.

- Unpacked with 7-Zip (`7z x -t# XDKSetupXenon2732.exe`, then `2.cab`): `XDK\bin\win32`, `XDK\include`, `XDK\lib\xbox`. Not in this repo.
- Runs natively on Windows (no WSL needed, unlike the Mac decomp).
- The installer normally registers the VC80 CRT side by side. Without it, `link.exe`/`dumpbin.exe` show
  an R6034 dialog and hang. Fix applied: copied CRT-only `.exe.manifest` files next to
  `link`, `dumpbin`, `lib`, `editbin`, `imagexex`, then touched the exes (Windows caches manifest lookups).
- Smoke test passed: `cl /c /O2 /TP` compiled a float function to `lfs`/`fmuls`/`fmadds`; `dumpbin /disasm` reads it.
- Always run these tools with a timeout and kill on hang: a CRT dialog blocks forever.

## Rich header: what was compiled how

| Rich id | Tool (VS2005 numbering) | Objects |
|---|---|---|
| 109 | C compiler | 456 |
| 110 | C++ compiler | 402 |
| 114 | C++ compiler, **LTCG (/GL)** | 443 |
| 120 | Linker | 1 |
| 123 / 125 | import lib / export | 5 / 22 |

To verify: 443 LTCG C++ objects is about the size of Prey's own source (Doom 3 engine + Prey game).
If Prey was built with `/GL`, code generation happens at link time:

- Per-object byte matching is not possible for those files. Cross-file inlining is allowed.
- Verification has to link the whole program (or large groups) with `/LTCG` and compare the final image.
- Function order comes from the linker, not object order.

This is the biggest open risk. First task: confirm with a small `/GL` test (compile + `link /LTCG`, read its Rich ids).

## Source bases

Reuse [prey-decomp](https://github.com/Zekken01/prey-decomp) (Mac 1.2, all functions matching) as the starting point.
Its `src/` is Doom 3 GPL + Prey SDK, corrected against a real binary. Expect these differences:

1. **Version.** 360 build is 2006-06-08, before PC 1.0 retail (July 2006) and well before Mac 1.2 (Dec 2006).
   Some Mac fixes will be absent; some pre-release code will be present.
2. **Platform layer (new code, no reference source):**
   - Renderer back end: D3D9/Xenos instead of OpenGL (`tr_*`, `draw_*`, image upload, shaders).
   - Sound: XAudio/XMA instead of OpenAL.
   - File system: Venom BPak loading (`VENOMBINPAK1.0`, "Use Venom Binary Pak File Loading").
   - Session/menu: `venom_*` commands, pad focus, delay load (already mapped for the menu port: `SPEC_venom_gui.md`, `mainmenu_cmds.c`).
   - Xbox Live / System Link (XONLINE, XNET, XHV voice), achievements, storage devices (`xstorage`).
   - Input: XInput pads, `g_VenomInput*`.
3. **XDK libraries** (D3D9, XAPILIB, LIBCPMT, ...): link from the XDK, do not decompile.
   Identify their functions by signature matching against `xdk\XDK\lib\xbox\*.lib` first and exclude them.

## Phases

1. **Repo and layout.** Same layout as the Mac decomp
   (`src/`, `config/`, `tools/`, `orig/` ignored). No XDK files, no game data, no original binary in git.
2. **Binary map.**
   - Function list from `.pdata` (16,362), plus jump tables and `.data` vtables from RTTI.
   - Match XDK library functions by masked byte signatures from the `.lib` files; mark them "lib".
   - Name Prey functions from strings (`hhX::Y` error messages, cvar/command tables, event defs) and from
     Mac symbols: map by call graph + string refs + vtable slot order (Mac vtables have names).
   - IDA 9.3 with the PPC decompiler on the decrypted PE.
3. **Compiler flag recovery.** Take a few small leaf functions from idLib (idVec3, idStr, idMath) where the
   source is certain. Search flags (`/O2` vs `/Ox`, `/Ob2`, `/Oi`, `/fp:fast`, `/GR`, `/EHsc`, `/GL`, `/QV*`/Xenon options)
   until they match. Then settle the `/GL` question.
4. **Comparison tool.** PPC compare with relocation masking (branch targets, `lis`/`addi` pairs, TOC-less
   absolute addresses). Per-function status file like `config/PREY/status.txt`. If LTCG: full-link compare by
   function, using the `.pdata` bounds of our image vs the original.
5. **Matching, in order:** idLib, then game code (Prey SDK, closest reference), then engine (Doom 3 GPL),
   then Venom platform code (written from the decompiler output).
6. **Relink.** Full image byte-identical except signing/XEX wrapping; optionally rebuild a runnable XEX.

## Open questions

- Repo: public, `Zekken01/prey360-decomp` (decided 2026-12-17). Must not contain XDK files.
- Goal: keep going (user, 2026-12-17), aiming at a full decompilation.
- Is there any other 360 build (demo, debug, beta) with symbols or a `.map`? A PDB would change everything.

## Venom changes recovered 2026-12-21

- **GUI text:** `DrawText` has text modes (GUI, menu, HUD, translation) set by the callers, draws controller
  button icons for the escape character 0xA3, and aligns by a per-font baseline read from the font file.
- **Sound time:** `GetHardwareTime` returns the hardware's clock when there is audio hardware, else
  `GetCurrent44kHzTime`, which takes no `this` (static).
- **Cheats:** `god` suspends the achievement statistics.
- **Base classes:** Venom's geometry fields are members of `idRenderModel` itself (0x58 bytes) and the GUI mark is
  in `idUserInterface` (8 bytes): `idTypeInfoTools::WriteVariable_r` contains both sizes. The `idRenderModel`
  constructor clears the index stream twice; the first memset has the size of the vertex stream.
- **Events:** `CPU_EASYARGS` is 0, so `ProcessEventArgPtr` uses id's generated `Callbacks.cpp` (30 KB).
- **BoundsInAreas_r** walks the area tree with a stack instead of recursion (written, not matching yet).
- `build/triage.py` style check: align every paired function against all three links and sort by the number of
  differing instructions; more than 50 functions over 1 KB are within 10 instructions.

## Venom changes recovered 2026-12-22

- **Save games:** one global `vxSaveGame` (0x836D0258, 0x7CC0 bytes, `src/venom/vxSaveGame.cpp`) runs every storage
  operation in the background: device selection, listing, creating, reading, deleting. Its methods return a step
  code that the menus poll. Autosaves have their own device choice.
- **Profile:** difficulty and chapter unlocks and the settings live in the gamer profile's title data
  (`ReadProfileSettings`, `UpdateProfile`). A game is saved to and loaded from memory (`WriteSaveGame`, `ReadSaveGame`).
- **Autosave:** `MoveToNewMap` saves at each map change, except for maps started with `devmap`.
- **Aim assist:** `hhWeaponFireController::DetermineAimAxis` steers shots towards a target in a cone around the crosshair.
- **Video:** `vxRenderDevice` plays WMV files with the XDK's XMV player and mutes them while the user's own music plays.
  The player changes the device's state directly, so `CloseVideo` sends all 86 render states again.
- **Partial inlining:** LTCG can move the start of a small function (a call, a test and an early return) into its only
  caller. Compare such a function in a link that exports it (`tools/minilink.py -x`).
- **Direct3D draw path.** `draw_common.cpp`, `tr_render.cpp`, `draw_arb2.cpp` and `Image_load.cpp` have `_XENON` versions of the shader
  passes, depth fill, stencil shadows, interactions, fog, blend lights, glow overlay and framebuffer copies on `vxRenderDevice`.
- **Copies of shader constants tell how they were written.** A loop over four components from a local or static array loads four words
  through a base pointer and stores them directly (`SetVertexConstant`); four explicit word copies give alternating direct loads and
  stores (the `drawInteraction_t` members, `XenonCopyConstant`); `memcpy` or a struct assignment gives a pointer-based copy.
- **`SetPixelShaderConstant` keeps its count argument.** LTCG folds the constant 1, but every caller still loads it into r6.
- **A failed map change** on the server (`xenonMapChangeFailed`) ends the Live session instead of starting the map
  (`idAsyncServer::ExecuteMapChange`).

### Main menu command handler (in progress)

`idSessionLocal::HandleMainMenuCommands` (0x827FD7F0) is written in `Session_menu.cpp`: lobby, scoreboard,
leaderboards, marketplace, loading screen viewer, quick match and resuming the newest save. In the full link it is
35,040 bytes against retail's 34,716 and does not match yet.

### Direct member access decides whether `this` becomes a constant

When every caller passes the same global object, LTCG replaces `this` in the callee by the object's address. One caller
that also reads or writes a member of that global directly (`xenonSaveGame.state == 5`) is enough to turn this off for
every member function it calls. Going through an inline accessor (`xenonSaveGame.GetState()`) or a local pointer keeps
it. Retail has the constant in nearly all members of `vxSaveGame`, `vxPlayerList` and `vxLoadScreens`, so their callers
use accessors here. `vxStats` members take `this` in r3 in retail, so `xenonStats` members are accessed directly.
`vxLoadScreens` is an object of its own (0x836D3E80), not a member of `vxSaveGame`: the constructor of the latter does
not touch it.

Small forms that decided a match in this code:

- An inlined `memset` numbers its registers differently from a `for` loop that clears the same array.
- `a = c ? x : y` gives one shared store at the end; `if`/`else` with a store in each branch gives two.
- Address-taken locals in an inner block share stack slots with locals of a later block.

- The save size and the loading screen viewer's variables are statics of `Session_menu.cpp`. `vxSaveGame::PollLoad`
  gets the size by pointer.
- `vxPlayerList::CheckTalking` returns `BOOL`.
- Still open: how the player list's row bounds check is written, `vxSaveGame::ToggleFilter` (retail stores in each
  case, like a `switch`), `StartNewest` and `PollNewest`.

### What the unidentified functions were

`tools/coverage.py` used to report 2.4% of retail as not identified. Most of that was a counting problem:

- **Leaf functions have no `.pdata` entry**, so `retail_functions()` cuts them after every `blr`. The pieces inside the known length of a placed function now count as that function (`idToken::NumberValue` alone was five "unknown" functions).
- **`/OPT:NOICF` keeps every copy.** The initialisers of `NUM_RENDER_PORTAL_BITS` and `ASYNC_PLAYER_INV_AMMO_BITS` are in retail once per source file that includes the header, over 230 times each. Identical code is matched by count.
- **A function with a `try` block** (every `CreateInstance`) has two words in front of it and a separate 20-byte catch block. They count with their function.
- **XDK code between two functions of the same library** (hand-written assembly, and the shader compiler that is in both d3dx9 and xgraphics) counts as that library's.

What was left was paired by hand and by call graph. `config/pairs.txt` holds those pairs (retail address and our symbol); `tools/coverage.py` and `tools/xprop.py` read it.

`idAnimManager` has a second flush (0x8261EBD0) that Venom calls at every map change. It frees all animations, used or not, except those with the byte at `idMD5Anim`+0x88 set, which nothing sets.

### More source forms that decide the code

- `do { ... } while ( ++i < 3 )` keeps a short loop from being unrolled.
- Assigning to an unused parameter reproduces a store to that parameter's home slot.
- `ULARGE_INTEGER size = { 0 }` stores the first member and clears the rest; `memset` gives one 64-bit store.
- A failure tail written out in every branch is merged by the compiler as in retail; a shared tail reached with `goto` is laid out differently.
- Variables declared after an early return are initialised after it. `idLangDict::LoadBuffer` and `vxLive::SendPeerInfo` needed that.
- A local copy of a value (`int difficulty = data[20]`) read before another store fixes the load order.
- Two multiplications by constants in retail are two statements; one expression is folded.
- `mask & ( 1 << n )` gives `slw`, `( mask >> n ) & 1` gives `sraw`.
- `a || b` with one return merges its blocks differently from two `else if` cases.
- `glConfig.renderer_string` reloaded at each test means there was no local copy.
- Naming the global object in some members of a class changes whether its other members keep a real `this`. `vxPlayerList::FindPlayer` and `RemovePlayer` match only when they name `xenonPlayerList` for the player count.

- Swapping a value through a reference (`static ID_INLINE void SwapLong( int &value )`) keeps its address across the call; `a[i] = LittleLong( a[i] )` reads the address again. `idWaveFile::ReadMMIOXMA` needed the first.
- `if ( !( str == "" ) )` keeps the inlined compare's result as a value with a branch for each outcome, as retail does in `LoadGame_f`; `idStr::Cmp( str, "" )` does not.
- `bool b = ( i != 0 )` and `bool b = !!i` differ from `bool b = i`; the beam parser needed the first.
- A constructor loop over a member array is unrolled up to 10 elements and kept as a loop at 11: retail's leaderboard rows are one array of 11, not 10 rows and a separate one.
- Reading a member that was just stored (`useEAXReverb && ...`) and reading its source again give different code.
- An unused by-value struct parameter lets the linker inline a function's early return into its caller.
- One caller that lets `&size` escape turns off alias analysis for that parameter in every caller.
- One caller that touches a member of a global object directly stops the linker from treating `this` as constant in the methods it calls. Inline accessors do not.
- Too many named locals in an inlined function leave dead stores; nesting the vector intrinsics removes them.
- Large functions with one caller need `__forceinline` and a body in the caller's file.
- `v.Cross( a, b )` and `v = a.Cross( b )` give different code.
- **Swapped operands of commutative instructions** are a property of the function's own source: three of our links agree on them in 13,680 of 13,682 functions. Unused declarations, dead code, companion objects and linker flags do not change them. What does is how a value is reached: by name, through a reference or pointer, or copied by an inline call. `const idStr &name = idStr( file );` instead of `idStr name = file;` matched `vxPakMap::AddFile` and `vxPak::ReadSingleFile`. `tools/permute.py -x -k ref` searches these forms.
- A mini link with `-x` and one or two companion objects reproduces the full link's code for most functions. Without `-x` the callers in the same file specialise the function and hide the real difference.

- `ServerScan`'s `REPLY_TIMEOUT` is 999, id's value, not the 2000 of the PC and Mac versions.
- The comparison follows addresses through branches, register copies and stack spills (`mask_flow` in
  `tools/ppcmask.py`). A call does not end an address: link-time code generation keeps addresses in volatile
  registers that the callee leaves alone.

- `x += y` and `x = ( x + y )`, `cond ? 1 : 0` and `cond` as an argument, `abs()` and `idMath::Abs()`, `v.Normalize()` and `v.ToNormal()`, and a vector copied by component or by assignment all give different code.
- `const bool &found = ( a == b );` and `const int &size = file->size;` keep one more temporary than a plain local. `vxPak::FindMap` and `vxPak::CloseFile` needed that.
- `if ( file->index == choice )` and `if ( choice == file->index )` give a swapped compare.
- Copying several parameters into plain `float` locals fixed the operand order of three products in `HH_DeformFatten`; references did not. `idVec3 v; v = a + b;` differs from `idVec3 v = a + b;`.
- The order in which zeroed locals are declared is the order of their `mr` instructions. One `int i;` at the top of a function differs from `for ( int i`.
- An early return after an error message gives a second copy of the string clean-up.
- Registers shifted by one before a call can mean an argument is missing; retail's callers also load arguments the function never uses.
- Neighbouring static variables share one base register, so their order in the file matters.
- Filling a list through `Ptr()` tells the compiler that it is allocated, and the null check in the destructor goes away.
- An array of six windings gives a loop in the destructor; six members give six calls.
- An unaligned vector load is `lvrx( p, 12 )`, `vsldoi 4`, `vor` with `lvlx( p, 0 )`.

- **Prologue order:** a large function loads string and global addresses in its prologue in the reverse order of
  their first use in the source. Comparing that sequence with retail gives the order of the statements, which
  is how the main menu handler's commands were put in order.
- One variable per scope: `BuildMapList` came from 849 differences to 9 with a `{ vxPakMap *map = new ...; }`
  block for each map instead of one shared variable.
- `if ( a && b ) X else Y` and nested ifs with Y written twice differ (`vxPak::GetRelativePath`).
- `goto done` before a shared `return 0` differs from a second `return 0`; a byte offset kept beside the loop
  counter differs from `table[i + 2]` (`idWaveFile::ReadMMIOXMA`).
- Members of a local struct set one by one keep their order; an initialiser list stores in member order.
- If a swapped operand survives every change to the caller, look inside the inlined function:
  `idMath::ACos16` uses `Sqrt`, not `sqrt`.
- `idVec3::ToNormal` has no test for the zero vector on the 360.
- **Retail is one link with `/Gy-` and `/OPT:REF` from `main`.** Without `/Gy` an ordinary function is not a COMDAT, so
  `/OPT:REF` keeps it even when nothing calls it, and only unused inline, template and generated functions go. LTCG
  inlines by the callers that are left, so this decides much of the inlining. With the flag one single link
  (`all_ref`) reproduces 15,135 functions (5.13 MB); the export-all and plain links only help to place the rest and
  a function counts as finished only when it is equal in `all_ref`.
- The function list in `config/` is wrong in places: exception data or the next small function is counted in, and
  some leaf functions are split in two (0x8260C108 and 0x82420ED0 are two examples). Compare code, not sizes.
- Source forms that change registers or operand order in this compiler: `idStr p = "x" + s` against
  `p = "x"; p += s` (moves registers through the whole function); `x = x + y` against `x += y` (operands of `fadds`);
  `.c_str()` against the implicit conversion (operands of `lbzx`/`stbx`); `v.x` against `v[0]` in inline headers
  (order of float sums in the callers); a call result named before it is tested; two loops that share one `int i`.
- The linker can inline only the start of a function into its callers (a call plus an early size test). A test that leaves
  early out of a `do { } while ( 0 )` block keeps the function whole, as in `Mem_ClearedAlloc` and `SetPolygonOffset`.
- Where a variable is declared (inside each loop or at the top of the function) decides the operand order of indexed loads
  and stores, and changes nothing else. Generated code does not depend on the rest of the image: of 12,872 functions of
  equal size in two of our links 28 differed, nearly all with changed source.
- A repeated 4-instruction epilogue in the middle of a function is an explicit `return` at the end of that block.
- **Saved registers swapped with otherwise equal code:** a value has one more use than in our source, one that leaves no
  instruction. It passes through the parameter of an inlined member (`vxPak::OpenPakFile` finished three pak loaders) or
  goes to a call as an unused argument that already sits in its register (`vxSoundCache::EndLevelLoad( mapstring )`).
  Calls to empty functions do not have this effect.
- **Uncalled functions in retail are evidence.** Because of `/Gy-` a helper stays in the image although every caller
  inlined it. `tools/orphans.py` lists them.
- `memcpy( &c, *text, sizeof( c ) )` with a separate pointer step orders a compare before the store of the pointer;
  `*(*text)++` stores first (`vxPak::ReadLine`).
- **Loops written in a function change which calls behind them are inlined.** In the 360 body of `ExecuteMapChange` (`LoadMapChange`, 6 KB)
  retail calls `Sys_Milliseconds`, `GetBytesNeededForMapLoad` and `AcquireThreadOwnership`, and ours inlined them until three loops were moved
  into small functions (`ClearSubtitles`, `SetClientInfo`, `SpawnClients`). Then the whole function matched. In `HandleMainMenuCommands` the
  branches before a call matter as well; the form there is not found yet. Dead code behind a stub does not count.
- **A short block behind the return that jumps back** comes from a test whose result is known on that path. In `LocalizeGui` and
  `LocalizeSub` the count is printed after the `if`/`else`; on the failure path it is 0, so the compiler skips the test.
- **Stores that come later than ours** can mean that the object is a parameter of an inlined function: `idCommonLocal::Frame` matched when
  Venom's frame step got `xenonUserState` and `xenonSaveGame` as references.
- Some last differences depend on data addresses. `R_AddSilEdges` and `R_CreateShadowVolumeInFrustum` are equal when the objects are linked
  in another order, so they need retail's data layout and no source change.
- 0x828141F0 is a one-instruction function that jumps to that body, so `ExecuteMapChange` is two functions.
- **Order of globals.** The addresses of a file's globals decide which of them share a base register, so the order of declaration
  shows in the code. Plain uninitialised globals are laid out in reverse order of declaration, objects with constructors in
  order, and globals with an explicit zero in a separate later block. `tools/dataorder.py` compares every file with retail.
- A reference to an array element (`const idPluecker &edge = cache[i];`), instead of writing `cache[i]` again, changes the operand order of the
  sums and products that use it. It finished `CullLightByPortals`, `RotateTrmVertexThroughPolygon` and `AllocShadowVertexes`.
- Where a local is declared counts: one at the top of the function is one variable, one in each of three blocks is three. This also holds for
  inlined functions: one `entry` in `idStrPool::AllocString` finished `idDict::Set` and `idDict::operator=`, one `i` finished
  `vxLive::ReadPlayerList`. `tools/hoist.py` tries it on the open functions.
- Rewrites of SDK or Mac source that once came closer can be wrong now that other causes are fixed. Putting the original lines back took
  `hhCreatureX::Think` from 6+4 to 2+0 and `CollisionBetweenEdgeBounds` from 59 to 19. Try the original first.
- A stack that retail walks with a pointer and a counter can be `stack[depth]` in the source (`TraceThroughAxialBSPTree_r`).
- Addresses that a loop hoists into registers stand in the reverse order of their first use in the loop, except tables that are
  `static` and never written: those count as constants and come first. `quickWeaponCVars` without `static` finished `MakeCurrent`.
- In the loops of `LegalScreen`, `StartupScreenThread` and `MapLoadingScreenThread` retail touches `backEndCache` before the ownership lock, in code
  that leaves no instructions. Ours touches it later, which costs 3 registers in each. What the code was is UNKNOWN; its declaration and file do not matter.
- `idWaveFile::ReadMMIOXMA`: one branch. When the seek table is empty, retail jumps to the `return 0` that the missing table uses, ours to the one behind
  the loop. 20 forms of the exit do not change that.
- Registers that rotate by one from some point on mean one temporary more or less before it. Two causes found in `UpdateProfile`: a direct
  `return false` takes `r3` early, a jump to a common return does not (`tools/exits.py` shows which is which); and a copy of code that
  the compiler later merges with an equal tail still uses up a register, where a `goto` does not.
- What retail computes before a call and keeps in a register is a named variable: `streaming` and `permanent` finished
  `idSoundShader::ParseShader` (51 structural differences).
- Order of the fields when a structure is filled in: value before type, and one `stats` variable, finished `vxLive::MatchEnd`.
- `StartupScreenThread` and `MapLoadingScreenThread`: in the layout block retail loads 0.5 first and computes h before w. 60 orders of the
  statements do not give that.
- Small links: `tools/context.py` finds, per open function, the few files that give the code of the whole program; `variants.quick()` then tests a
  variant in seconds instead of 100. `config/context.txt` has the functions that have one.
- `idStr` has two `operator[]`: the const one returns a value, the other a reference, and they give other registers. `vxRenderDevice::ReadLine`
  became equal when its `const idStr &` parameter became `idStr &`. For lists of pointers the two compile alike.
- When every caller passes the same constant (or the same `this`), the linker drops that parameter from the function it keeps. A function that
  still takes it in retail has a caller that passes something else: `ResolveTo` is called on `this` in `Present` with 2, and
  `SetVertexShaderConstant` with a count that is not 1 (13, in `RB_ARB2_DrawInteraction`).
- Compile only the files in `config/files_*.txt`: the link takes every object in `build/obj`, and five strays cost 23 functions once.
- The three links inline differently. Retail lies between the plain link and the one with `/OPT:REF`, so a
  function whose only difference is an inlined or a called helper can be right in the source already.

### Tried without success

- The last swapped operands of `vxPak::MountContent` (1), `vxLive::ReadJoin` (3), `idCommonLocal::Error` (4) and
  `HandleSaveGameMenuCommand` (9) do not react to where variables are declared.
- `vxPak::BuildMapList` (9 swapped operands): only the number of `vxPakMap *` locals matters, not which blocks have their own. The counts
  tried between 3 and 68 leave 5 to 28 swaps, the best with 20 locals.
- `vxPak::PrecacheImage`: retail compares the first extension with two pointers; 10 forms of the test give one pointer and a difference.
- `idRenderWorldLocal::CullLightByPortals`: retail computes the plane distance in double precision; double constants and a double variable still give single-precision code.
- `idCollisionModelManagerLocal::ChopWindingListWithBrush`: retail steps pointers in the first loop.
- The base and index order of `peers[i]` in `vxLive::SendPeerInfo`, `ToggleReady` and `RemovePeer`.
- `vxVideoTexture::Draw`: about 55 variants and field orders; only registers differ. Retail takes the register of the zero for `ZeroMemory`
  before those of the sizes, yet clearing earlier in the source changes the structure.
- `RB_ARB2_DrawInteraction`: 25 ways to copy the constants. Retail gives each word its own register, as in compiler-generated assignments.
- `idDeclFile::ParseBuffer`: 14 forms; retail spills `buffer` and keeps the text "Missing decl name" in a register.
- `HH_DeformRipple`, `HH_DeformMelt`, `HH_DeformPinchPoint`: about 140 forms; one or two swapped operands are left in each.
- `R_DeriveLightData`: four forms of the direction set-up for parallel lights.
- `R_BeamNormalize` is not 0x82869C80.
- `vxPak::Open`: retail keeps the constructor loop of a local array of four strings; ours is unrolled in every form tried.
- `idAudioBufferXenon`'s constructor: about 15 store orders, and a search over about 2,000 (`tools/orderclimb.py`): the best leaves 8 instructions
  and is too scrambled to be the source. The order alone does not explain it.
- `vxStats::Reset`: the order of its statements has no effect (`tools/orderclimb.py`).

### Menus, GUI scripts and gamepad input

- **`idWindow::HandleEvent`** takes the gamepad buttons `K_JOY1`-`K_JOY20` and the stick axes (`SE_JOYSTICK_AXIS`) and
  repeats a held direction (`xenonPadState`, one timer per direction). `RunPadScript` runs the window's `onPad...`
  script. Both have retail's instructions; `HandleEvent` differs only in the distance between two float constants.
- **Cheat codes:** `vxUserState::CodeButton` compares the pressed directions with three sequences of six and unlocks
  the difficulty, the chapters or the concept art.
- **Five Venom GUI script commands:** `pushFocus` and `popFocus` (remember the focused window), `flushImage` (frees a
  window's background), `registerButton` (makes a background a button icon for text) and `venom_noSaving`.
- **`StartMenu`** reads why the menu opens from `xenonMenuReason`: an error, the end of a match, a left game, an
  accepted invitation, a failed autosave.
- **`disconnect`** shows the map loading screen while it saves the profile, frees the level's images, opens the
  `frontend` pak and reloads the GUIs.
- **`XHasOverlappedIoCompleted`** is how Venom tests for a finished background operation. The macro reads through a
  volatile pointer, so the value is loaded where the test stands. A plain comparison lets the load move.
- `if ( c ) { F( x, 1 ); } else { F( x, 0 ); }` becomes one call with a branch around the argument; `F( x, c ? 1 : 0 )`
  becomes `cntlzw` arithmetic.

### Notes for the next session (117 to 115 open functions)

- A flag that retail normalises with `clrlwi` after it was set in branches is a plain `a || b || c` expression, not an
  `if`/`else` (`vxSoundEmitter::UpdateSubtitle`).
- A length passed as an argument can need a named vector and a named length, as in the function's other branch
  (`vxSoundWorld::ResolveOrigin`: equal in a test link, but still open in the full build).
- `backEndCache` is only declared `extern` in our source, so our links put it at address zero. Retail has it at 0x82A3B3C0,
  behind the frame timings. The definition is being tested in the working copy `prey360-w2` (uncommitted there). Other
  symbols that nothing defines should be listed the same way.
- `vxPlayerList::SetTalking`: ours loses the `isTalking` test because both callers pass 1. Retail kept it, so a further
  caller, inlined or removed, probably passed a variable.
- No gain: `vxLive::MatchEnd`, `vxStats::Reset` (store order left), `CVenomPakEntry::SetPath`, `ReadProfileSettings`,
  `PollLeaderboard`.

### Data layout: the linker's rules, read off retail

Which base register and which order of address loads a function gets depends on where its globals are, so the data has to be
laid out as in retail. `tools/dataregion.py` lists the globals out of place (17 of about 1,880 now, mostly the last rule).

- Zero data without an initialiser: last declaration first. With an explicit `= 0`/`= false`: first declaration first, in a
  region of its own. A `bool` without an initialiser and without `static` goes to yet another region.
- Objects whose constructor the linker can fold into constants stand among the cvars with their values in the file
  (`xenonMenuReason` is `{ -1, 0 }` there). Objects with an empty constructor stand behind `sessLocal`.
- Later small globals fill the gaps that alignment leaves, whatever file they are in. A lone small global far from its file is
  usually this (Game_local's `gameExport` lies before `win32`) and not a sign that it belongs to another file.
- A symbol that no file defines is at address zero in a link with `/FORCE`. Linking without `/FORCE` and with the XDK
  libraries lists them in a second (`backEndCache` and `backEndCommandsRun` were missing).
- A global used in inlined code (`mem_attributesSet`) must be a plain global: as a `static` it changes the register order in
  every copy.

### Swapped operands: count the named locals

The code generator numbers the variables of a function, and the order of the operands of commutative instructions depends on
these numbers. Identical inlined loops can therefore have different operand orders, and one more named, initialised local
turns some of them around. Mostly only the total counts, not the place. About 22 of the open functions differ in nothing else.
The effect repeats about every 32 locals in some functions (every 8 in small ones) but not in all: in others it is a threshold.

Scan of 89 open functions with 0 to 63 extra locals in whole-program links (`structural + register differences`):

| Function | now | best | extra locals |
|---|---|---|---|
| `idGameLocal::InitFromSaveGame` | 0+2 | 0+0 | 16 or more |
| `vxPak::MountContent` | 0+1 | 0+0 | 23 to 46, 55 to 63 |
| `vxRenderDevice::LoadingScreenThread` | 0+1 | 0+0 | 12 to 15, 44 to 47 |
| `GetObstacles` | 85+3 | 1+0 | 32, 33, 40 |
| `hhMonsterAI::UpdateAnimationControllers` | 181+1 | 4+0 | 32 |
| `idCollisionModelManagerLocal::TranslateTrmEdgeThroughPolygon` | 18+16 | 0+8 | 56 |
| `hhWeaponFireController::DetermineAimAxis` | 70+3 | 13+3 | 50 to 55 |
| `vxSaveGame::PollLeaderboard` | 4+4 | 0+4 | 2 or more |
| `CVenomPakEntry::SetPath` | 2+13 | 0+2 | 4, 12, 20, ... |
| `HandleMainMenuCommands` | 19+597 | 8+445 | 62, 63 |

So retail's source has more named values there, or the functions they inline have. It is not one general offset: with 32 more
locals in every function of six files, 57 of 189 equal functions break. No compiler switch changes it (some 50 were tried;
`/Zi` and `/Z7` neither). The filler locals of the scan are a measuring tool only and must not go into the source: what is
missing has to be found. An unused object with a constructor (`idVec3 x;`) counts, an unused `int x;` does not.

- `tools/swapsig.py` counts the operands that stand in the other order than in retail; `tools/localshift.py` tries extra
  locals. The small link used for it has to show the same swaps as the whole program (`str.cpp`, `heap.cpp`, `lib.cpp`,
  `dict.cpp`, `lexer.cpp` and `token.cpp` are often enough; then a trial takes two seconds).
- `idList::Append` and `Insert` with `newsize -= newsize % granularity;` make `BuildMapList` equal in a small link (with one
  shared `map`, `return num++` and 16 to 22 further locals), but a full build with that template lost 47 equal functions, so
  the present form is right. Header changes have to be judged by a full build.
- `tools/fewer.py` tries natural rewrites (values used once written in place, one variable for several scopes); none helped in
  the eight functions tried. `tools/variants.py` tries any source variant in whole-program links.
- `vxPak::BuildMapList`: one shared `vxPakMap *map` and 25, 26 or 30 further locals (mod 32) leave 1 of 205 operands wrong;
  a variable per block, as now, leaves 9.
- `vxPak::MountContent`: 1 to 9 locals fewer than now give all operands in the small link.

Other levers of this round:

- An inlined accessor instead of the member (`GetUnknown42()`) changes the order of scratch registers
  (`vxRenderDevice::StopLoadingScreen`).
- Two calls in two branches that the compiler joined count as two call sites, and the linker then keeps a function out of
  line that it would inline for one (`vxUserState::SigninChanged` and `SetGamertag`).
- Methods of Venom's singletons often name the global itself (`xenonUserState.`, `xenonPlayerList.`) instead of `this`.

### Functions retail keeps prove calls in its source

In a link from `main` with `/OPT:REF` the linker drops an ordinary function that nothing reaches, but keeps one that is
called and inlined everywhere. So a function that stands out of line in retail and is missing from our retail-like link was
called somewhere in retail's source, where ours has it written out by hand or lacks the call. The list was 118 long, 107 now:
compare `config/coverage_all.txt` with the map of `all_ref`.

- Found this way: `vxStats::LoadStats`, `SaveStats` and `SetDifficultyUnlocked`, `idCmdSystemLocal::ExecuteCommandText`,
  `Sys_PollMouseInputEvents`. Ten accessors that stand among a file's functions in retail are defined there, not in the class.
- Still without a caller: `IsCompressedFormat`, `ResolveTo` and `SetVertexShaderConstant` of the render device (`WriteTGA` has one now),
  `vxLive::LeaveMatch`, `vxPakMap::NameStartsWith`, `idSessionLocal::XenonSpinFrames`, `Sys_ReturnKeyboardInputEvent`,
  `GLimp_RenderThreadWrapper`, `Com_SetMachineSpec_f`, `idDeclAF::Save`, `idParser::SetPunctuations`, `idMat2::InverseSelf`,
  `hhWeapon::AmmoRequired`.
- Linker options were checked: `/DEBUG`, `/OPT:ICF`, `/PROFILE`, `/FIXED:NO`, the XDK libraries and objects with `/Z7` do not
  change what is dropped; `/OPT:NOREF` keeps 6,800 functions that retail does not have.

What counts as a call (tested with small programs, 2026-12-26; the list is now made by `tools/dropped.py`):

- a call that is inlined, stands behind a `return`, in `if ( 0 )` or behind an inline function that is always false;
- the address of the function, taken anywhere, even in a function that is itself dropped (a command registered there, a thread started there);
- for virtual functions, creating an object of the class or calling them, again even in a dropped function.

A plain call in a function that is itself dropped does not count.

Other findings of this round:

- RTTI has two of Venom's own class names, now used: `CVenomPakEntry` (was `vxPakFile`) and `CVenomPakTextureEntry`, whose
  fields `vxPak::PrecacheImage` reads.
- Strings that share one base register are file-scope arrays, not function-local ones (`R_InitOpenGL`).
- Of the functions called unknown, a third are several small known functions in one row of the list. Not written yet: the
  constructor at 0x82910270 of an unused global of 0xCDB0 bytes at 0x83C28048 (64 entries of 800 bytes and one more).
- `BoundsForRotation` (0x828DF808) and `CollisionBetweenEdgeBounds` (0x828E0968) are written but were not tracked; they
  differ in load and operand order.

### Parameters every caller passes as the same constant

The linker propagates such a constant into the function and drops the code that depends on it. The dropped code has been
numbered by then, so it still changes the order of operands and registers, exactly like the "missing locals" above. The
register of the parameter is still loaded at every call, which is how to find them: `tools/constargs.py` lists them.

- `CVenomPakEntry::SetPath( const char *, bool )` is always called with true and puts the base path in front;
  `SetName( const idStr &, bool )` is always called with false and does not. With `if ( addBasePath ) { ... } else { ... }` in
  both, both are equal. Such a branch needs a reason in the calls and in the code that is left; it must not be invented.
- Still open with a constant parameter: `vxVideoTexture::Draw( 0 )`. Using it as frame flags, time, lock level or lock
  flags, or render target index changes nothing; a branch that writes `current` changes the code but not the right way.
- Test these in whole-program links. In a small link the function is exported, so its parameters are unknown.

### Vector code

- Venom wrote it with `XMVECTOR` values filled member by member (`v.v[0] = ...; v.v[1] = ...;`) and the inline functions of
  `xboxmath.h` (`XMLoadFloat3`, `XMLoadFloat4`, `XMVector3Dot`), not with aligned float arrays and `__lvx`.
  `idParticleStage::ParticleColors`, `idSIMD_Xenon::Dot` (planes) and `BlendJoints` are equal that way.
- `BoundsForPointRotation` differs in two swapped register pairs, `BoundsForRotation` still in the order of instructions.
- `tools/vmx.py` decodes the VMX128 instructions, which capstone does not know, and lists values by data flow.
- A small link shares the base registers of float constants like the whole program only if `Physics_Player.cpp` is in it.
  `tools/context.py` adds it to every link. Why is unknown.

### Library code on the open list

`std::length_error`'s constructor at 0x822E31B8 is byte-identical to the one in `libcpMT.lib` and lies among that library's
functions, so it is library code and not Prey's. The other `std::` functions on the list lie in the link-time block and are
Prey's copies.

### Tests on a parameter that every caller seems to pass as a constant

`vxPlayerList::SetTalking` and `vxPakMap::AddFile( const char *, unsigned int )` keep tests in retail although every call passes constants.
The linker keeps such a test if one call passes something that it learns to be constant only later: a parameter of an inline helper, the
return value of a function, or a variable that was tested with `== 1` just before the call. Literals, enums, `static const` and `cat++`
count as constant at once. Both functions match since their callers do that (2026-12-26). Before, this section said they could not be recovered.

### What address masking hides, and the initialiser table

A function counts as equal when only addresses differ. Two checks look at what is behind the addresses:

- `tools/literals.py`: strings and float constants. It found eleven functions with a wrong text or number, now corrected: the
  death messages (retail replaced the colours `^1` and `^2` with `^0`), the alien text speed (1/33, one step per 30 Hz
  frame), the file id of the buffer sizes, the allowed path for map screenshots, sound name completion, and log lines.
- `tools/inittable.py`: the static initialisers stand in link order, one per global object, so they list every cvar, event
  and object with a constructor or destructor. Retail has 2,794, ours 2,785, and 2,785 agree. The rest of retail's are the C runtime's and libraries' at both ends.
  - 34 cvars of the PC version do not exist on the 360 (`com_imageQuality`, `r_multiSamples`, `r_customWidth`, ...), nor do
    `DemoFile.cpp` and the Maya importer.
  - Six engine files include the game header (`DeclManager`, `Session_menu`, `vxVoice`, `vxContent`, `vxRenderDevice`, and
    probably `vxGamepad` and `Translation`: the table only gives the position between two files).
  - An object whose constructor folds to constants still registers its destructor, even an empty one, so an empty user
    destructor is visible (`xenonMenuReason`, `xenonSearchHosts`).

### The main menu handler, and what it taught

`HandleMainMenuCommands` (35 KB) went from 19 structural and 1,353 register differences to 0 and about 200. All 8,679
instructions are now the same operations in the same order. What did it:

- **Compare the stack frames** (`tools/frames.py`). Ours was 800 bytes too large: a line buffer of 1,024 bytes is 256 in retail,
  and `venom_inviteMatch` writes the player name code out, where ours called the helper that only `venom_QuickMatch` uses.
- **The inliner has a budget for the whole function.** Retail inlines the string destructors up to one point and calls
  `FreeData` behind it. A slightly too small function inlines one more, and every register behind it shifts. The two
  corrections above moved the limit to retail's place.
- `x == 'R' ? 1 : 0` and `( n == 1 ) ? true : false` take one temporary more or less than the bare comparison. The scratch
  registers go round in emission order, so one temporary shifts all that follow until the next call.
- A value updated in place (`flags |= ...`, `bit <<= n`) keeps its register; one expression takes a new one at each step.
- A name for an intermediate value (`const char *text = va( ... )`, `int num = xenonMaps[ i ]`) moves the stores around it.
- Left there: three hoisted values are ranked differently (`""`, `xenonSaveGame`, 20), and the operand order in two inlined
  `idStr::ToUpper` loops.

`srfTriangles_t` holds the vertex stream and the index stream as two members, not one struct: retail's `operator=` copies 24 and
36 bytes apart. A struct of 60 bytes would be copied with `memcpy`.

### Later the same day

- The scores of float-heavy functions were too high: other float registers counted as other instructions. With that fixed,
  most of them are structurally equal, for example `GuiTrace` (0+9) and `TranslateTrmEdgeThroughPolygon` (0+26).
- `tools/constpool.py`: the program uses the same 459 float constants as retail. Only their order differs in 39 places, by whole
  functions, and that decides which constants share a base register (`StartupScreenThread`).
- `vxRenderDevice::DrawRotatedQuad`: retail computes y before x and updates one value in place (`hs += y`). In that form the centered
  branch has retail's operations in retail's order. A value that is assigned twice is not substituted into its uses, and that
  sets the order of the stores.
- `HandleSaveGameMenuCommand`: five spots are left, all operand orders. One more pointer variable before `deleteGame` fixes three of
  them and breaks the five after it, so retail has one more there and one fewer behind it.
- `tools/variants.py`: `multi()` tests variants of many functions in the same whole-program links.

### Libraries in the link, and forms of access

- The reference link now takes the XDK libraries in (`tools/match.py`). Without them the linker thinks that only our code calls
  the C++ library's string functions and specialises them; eight rows of the open list were only that.
- The two XDK sample functions and `idAudioBufferXenon`'s constructor: plain fields first, then the channel map as initialised
  arrays, then the rest. Search the order of the fields with the arrays as one block.
- **How a component is read matters.** `v[0]` goes through `operator[]` and leaves a reference behind that `v.x` does not.
  One such change made `ClippedProjectionBounds` (5.7 KB) equal and took `GetObstacles` from 30+66 to 0+2 and
  `hhMonsterAI::UpdateAnimationControllers` from 19+144 to 0+1. `a += b` and `a.Append( b )` differ in the same way
  (`idWindow::HandleEvent` 8+15 to 0+2). Plain values and value parameters leave nothing behind.
- What an inlined function looks like inside does not matter for `idStr::Append`; how it is called does.
- `tools/callforms.py` toggles these forms: `-climb` in a small link, `-whole -climb` in whole-program links.
- `BoundsInAreasStack`: only mixed forms come close (0+2 with `maxs[0] - center[0]` and `maxs[1]`), so the real source is another.
- `UploadCubeTexture`: one instruction is left, retail's `mullw.` for the loop count `size * size`; about 50 forms fail.
- `BoundsInAreasStack`: 700 more forms (seven ways to write one distance, five the other, ten to fill `extents`, two for `center`) give 4+9 at best.
- `HH_DeformWindBlast`: a zeroed vector `push` with `x` set gives 0+1. The last swapped operand is `push.x + xyz.x`; the same with `len`,
  `v` or `push` declared elsewhere, computed earlier or split into steps. `v.Zero()` before `v` is set makes it equal but does nothing,
  so it is not the source. A test of this function has to be a whole-program link: compiled alone the operand order is another.
- Extra locals (1, 2 and the odd numbers to 27) in 19 renderer functions: `LoadingScreenThread` 0+0 with 13 and 15, `CreateOverlay` 0+2 from 11 on, no other
  function comes near. `R_ParticleDeform` is best with none.

### Brackets and names in inline functions

- `tools/weakinline.py` lists, per open function, the inline functions that few equal functions use. `tools/headerbench.py` tests a header
  change in whole-program links and compiles only the objects that name the function (3 minutes, three at once).
- `idBounds::PlaneDistance` was such a suspect: with the sum of the corners before the plane, and a name of its own for each value,
  `R_CreateShadowVolume` went from 17+19 to 0+1, `CreateOverlay` from 0+4 to 0+2 and `TraceTrmThroughNode` from 9+36 to 3+29.
  The same in `PlaneSide` loses `RotateTrmVertexThroughPolygon`; a named mask loses `R_CalcPointCull`.
- Proven as they are, a bracket around the middle product loses 20 to 95 equal functions: `idVec3::Length`, `LengthSqr`, `LengthFast`,
  `NormalizeFast`. (In a small link the same bracket takes `GuiTrace` from 0+9 to 0+5: small links mislead here.)
  `idPlane::RayIntersection` with `Distance` or written out loses three. Brackets in the two-argument `idBounds::AxisProjection`,
  the `idMat4` product, `R_LocalVectorToGlobal` and `R_LocalPlaneToGlobal` bring next to nothing.
- `vxRenderDevice::DrawRotatedQuad`: some 900 random forms (brackets, casts, order, declarations) do not improve the centered branch.
- The screen threads' layout constants fit n / 100 (85, 41.666, 6.5; 66.41 only fits so), and only the height of the narrow screen is not folded.
- `RB_ARB2_DrawInteraction`: copying the constants as floats gives retail's registers but for six, only with `lfs` and `stfs` where retail
  has `lwz` and `stw`. About 60 forms in all; what makes the linker copy them as words without reusing the register is open.

### Data layout: `tools/datashift.py`

- Equal functions form the same addresses at the same instructions, which pairs every global of ours, statics and members
  included, with retail's. The tool prints each place where the distance changes. Work from the lowest address up: one wrong size
  or one extra variable shifts, and through alignment gaps reorders, everything behind it.
- The zero data from 0x829CF880 to 0x82A40000 lies exactly as in retail. What was wrong: `g_rdRenderCrop` (render demos, not in
  retail), `xenonMapKnown` (32 entries, not 64), the profile buffer (256 bytes, not 1,024), the JPEG playback in `Cinematic.cpp`
  (not compiled in retail), `selectorCookie` (starts at 1, so it is not zero data), the places of `xenonContentEnabled`,
  `xenonProfileData`, `xenonConceptArt` and `numShadowIndexes`.
- `R_AddSilEdges` became equal through this alone, and the main menu handler lost nine differences.
- Next: the initialised data (0x82989000 to 0x829CF000) and the zero data from 0x82A40000 on.

### Two corrections

- **Header tests before 2026-12-25 are void** if they ran through `tools/pv.py` with one recompiled file: the linker takes an
  inline function from the first object that has it. The tool now recompiles everything when a header changes. Redone since:
  `idVec3::FixDegenerateNormal` (it does matter: `GetPlane`, `CreateProjectionInfo`), `idStr::Append` (the present form is the
  best), `idPlane::RayIntersection` (no better form), `idBounds::AxisProjection` (the present form is the best).
- `tools/audit.py` found two functions that counted as equal and were not: `vxPlayerList::AddRecentPlayer` (retail moves 16
  entries, one past the end) and 0x827D9130, which is `idServerScan::GetChallenge`. `config/names.txt` holds such corrections.
- The library order on retail's link line is `d3d9 d3dx9 xgraphics xnet xaudio libcpMT xonline libcMT xhv xapilib xmedia`, read off
  the places of the library code and data. The entry point is the C runtime's startup, not `main`; with it the tables at the start
  of the initialised data are retail's.
- `idVec3::operator=` with `a[0]` instead of `a.x` loses 367 equal functions: the vector header is right as it is.
- Sizes of our reference image against retail: read-only data 224 bytes less, initialised and zero data about 1.2 KB less, code
  59 KB more (functions that retail's linker dropped).

### Initialised data

- `tools/dataalign.py` (compares the words of both data blocks, pointers by the string they lead to) shows the contents.
  The engine's initialised data is the same from 0x8298A300 to 0x829934FC, 36 KB.
- Order within one object: globals first, in the order of declaration, then statics in the order of first use. `r_vidModes` and
  `userCmdStrings` are therefore `static`, but `quickWeaponCVars` is not: as a static it breaks `MakeCurrent`.
- Found and added: Doom 3's two scan code tables, three objects that nothing refers to (`unusedDefault`, `vxUnused256`,
  `unusedChecksums`, names unknown). `GameStateStrings` has eight places and seven strings.
- `ui/Translation.cpp` links before `ui/RegExp.cpp`.
- Left before 0x82995718: `quickWeaponCVars` before `userCmdStrings`; `nextChannel` (starts at 4) at 0x8299382C; `e3_rdFadeSoundLast`,
  `session`, `selectorCookie`, `fileSystem` stand together at 0x82994AC0, before the button code tables. Then MD4's padding before
  `idHashIndex::INVALID_INDEX`.

### Offsets in the data section

`python tools/datashift.py -places` counts the addresses that stand at the same offset in their section as in retail: 8,706 or more of 9,593
in `.data` (2026-12-25). Rules learned on the way:

- Objects whose constructor the linker folds run forward through the link order (`Math`, `Matrix`, trigonometry table, `Vector`,
  the cvars ...). The trigonometry functions are a file of their own with a 128-byte aligned table.
- A zero variable with an explicit `= 0` goes to a region of its own; one without fills the first alignment gap that it fits. A
  missing or extra `= 0` therefore moves a variable by megabytes (`ip_socket`, `activeVoices`) and shifts everything behind it.
- One 128-byte aligned zero variable (`xenonTreeStack`) sets the alignment of the whole zero data.
- A file compiled without the precompiled header keeps a copy of every constant in the headers (`METERS_TO_DOOM`).

### The image has retail's shape (2026-12-25)

- **Link with `/OPT:REF /OPT:ICF`.** Retail's linker folded equal packaged functions; ordinary ones are not packaged (`/Gy-`)
  and stay double, which had looked like `/OPT:NOICF`. The comparisons in the weeks before used `/OPT:NOICF`, which kept 1,100
  more copies (58 KB).
- With it the function table has retail's length exactly (16,362 entries), `.data` has the same size to the byte, and every
  section behind `.text` starts where retail's does. `.text` is 584 bytes larger, `.rdata` 328 bytes smaller. Retail has one
  more small section, `.XEXID`.
- The rest of the code section is a matter of order: a folded or packaged function stands where the first object that has it
  stands. `tools/codeshift.py` walks both sections side by side.
- `tools/surplus.py` lists functions of ours without a partner in retail. The vtables (paired by class name) agree in length and
  code in all 578 classes. Fixed on the way: three pure virtuals of `idFileSystem`, one of `idSoundSystem`, one too many in
  `idSoundEmitter`, `InitOpenGL` without the `glGetError` report, `WriteCDKey` empty.

### The order of code gives the source structure (2026-12-25)

The linker's code generator walks all functions again and again, from the last object of the link to the first and in each file
from the last definition to the first, and emits a function once everything it calls is done. The output keeps each object's
functions together in that order. `tools/callgraph.py` builds the calls before inlining (every file compiled with `/Od /Ob0`;
a function whose address is taken and what the unwind tables call count too) and predicts 95% of our own link's order.

- `tools/runs.py <file>` prints retail's order of a file's functions with the depth (pass) that our source gives each. Within a
  pass the place in the file must fall. A restart from pass 1 is the start of another object. `tools/sourceplace.py -m <moves>`
  says for every misplaced function whether another place in the file explains it (`-w` moves it) or whether its depth is wrong,
  that is, whether our source calls something else than retail's.
- `tools/moves.py` lists what stands elsewhere than in retail, comparing the two function tables by length alone.
- `tools/defsort.py` sorts the definitions of a file whose original order is unknown by falling retail address.
- An inline function belongs to the first object of the link that has it, so an accessor used in `Session.cpp` puts its callers
  in `vxLive.cpp` a pass later than a direct member access.

What it showed:

- `Session.cpp`, `vxSaveGame`, `vxPlayerList`, `vxLoadScreens`, `vxUserState` and `vxSearchHosts_t` are one file.
- `vxLive` is two files (the second has the lobby), `CVenomPakEntry`/`vxPakMap` and `CVenomPakTextureEntry` one each, `Sys_Init`
  stands alone. With that the static initialisers agree with retail's one for one, 2,785 of 2,785.
- Venom's own files stood in our source in exactly the reverse of retail's order. Turning them round made
  `LoadingScreenThread` equal, which no change to its own code had.
- Static helpers of ours that retail does not have as copies are plain inline functions now. `SendVersionCheck` is empty.

### What a file mentions

- `static` functions of a header stand in retail beside the first user the compiler meets coming from the end of the file.
  `tools/runs.py` on `vxRenderDevice.cpp` read this way gives the order of its parts.
- Retail's `draw_arb2.obj` and `draw_common.obj` hold none of the Direct3D header's static functions, so these files set shader
  constants through `renderDevice.SetVertexShaderConstant`, never through the device.
- `tools/liborder.py` compares the order of library objects. An object is linked when something first needs it; retail needs
  `d3d9:draw.obj` before `d3d9:shader.obj`.
- `LoadingScreenThread` calls `idAsyncNetwork::LoadingPacifier`; the copy of it that stood in our source is gone.
- Function statics are laid out in the order in which their functions are emitted. `OSPathToRelativePath` came a pass late
  (`strchr` on a buffer that is not const picks the inline C++ overload), which shifted 500 addresses by 1 KB.
- The inline forms of the shader binding are defined in `vxRenderDevice.cpp`: `draw_arb2.cpp` and `draw_common.cpp` have them
  inlined, but their objects do not mention the Direct3D functions.
- 9,316 of 9,738 data addresses are in place. 299 entries of the function table stand elsewhere (`tools/moves.py`).
- `idMath::Fabs` calls the overloaded `fabs`, not `fabsf`. That gives four renderer functions retail's depth and made five
  functions equal; `ConvertMAToModelSurfaces` differs since then. `vxGamepad` has a destructor (its body is unknown, taken as
  empty), which puts the quit functions a pass later, as in retail.
- `tools/depths.py` cuts retail's order and ours into passes and lists the functions that stand in another pass.
- `vxStats::Reset` clears 32 records one by one; the compiler joins the calls into one `memset`, but computes the address first.
  The code is the same for any split of the 0x980 bytes. 32 `vxStatEntry_t` fit exactly, which is why that type was taken.
- `idParticleStage::ParticleColors` loads its vectors with the intrinsics, not with `XMLoadFloat4`: otherwise that function would
  belong to `DeclParticle.obj` and `vxRenderDevice::SetWorldViewProjection` would come a pass later than in retail.
- `SetVertexShader` and `SetPixelShader` have the binding written out. The inline forms stay in `vxRenderDevice.cpp`; the
  constructor mentions them through `SetVertexShaderIndex( -1 )`. Calling the functions from the header instead leaves calls that
  retail has inlined, and defining the inline forms in the header links `d3d9:shader.obj` too early.
- Small functions of eight bytes that only jump elsewhere have many equal copies; `tools/depths.py` lists them under a wrong name.
- Order of `vxRenderDevice.cpp`: `Init`, `LoadMapBuffers` to `DumpTexture`, the group with `SetBuffer` and the drawing functions,
  then the rest. `tools/copyorder.py` shows it: with this order all copies of the Direct3D header's static functions stand as in
  retail, `SetOrtho` and `PlayVideo` get retail's pass, and `d3dx9` is linked in retail's order. `d3d9:shader.obj` still comes one
  place before `d3d9:draw.obj`; that does not follow the places of the functions.
- `idImageManager::BeginLevelLoad` only sets its flag. The purge loop behind an early `return` still counted as a mention.
- `SetTextureMatrix` and `SetModelViewMatrix` are equal with `XMMatrixTranspose( m )`: the float pointer becomes an `XMMATRIX` by implicit
  conversion. Written out as `XMMATRIX( m )` the rows were merged before all four were loaded. Implicit conversion and a written-out
  constructor give different code, so wherever an argument is written `Type( x )`, try `x` alone, and the other way round.
- The function table has no entries for leaf functions, so `tools/moves.py` never showed those at a wrong place.
  `tools/leaforder.py` compares by name and finds them; `-w` moves the ones that another place in the file explains. That took
  the list from 160 to 99. 48 of these still look like a matter of place, 51 call something else than retail's source.
- `vxLive`, `vxLiveLobby` and `vxStats` read the controller through a shared inline function (`XenonControllerID`, name unknown):
  the plain read of the variable puts `UpdateBandwidth`, `SetQosMap` and `StartReadAchievements` a pass too early.

### What the depth of a function says about its source

A call that leaves no code still counts for the order. These follow from it; all matching functions stayed equal:

- `idSessionLocal::SaveGame` is inline on the 360: `if ( autosave ) Autosave(); return true;`. That explains the unused save name
  in `MoveToNewMap` and why `SaveGame_f` prints "Saved" without saving. Both are id's original lines again.
- Venom's save functions read the controller in place, probably with a macro (`ACTIVE_CONTROLLER`): a helper function would put
  them a pass later, and `PollReadProfile`, which does not need the value, stands among them. The two helpers of ours are gone.
- `idSessionLocal::UpdateProfile` is one function; the `ProfileStep` of our source is gone.
- `vxPakMap` is a file of its own, behind `CVenomPakEntry`.
- `idUsercmdGenLocal::Mouse` has id's loop, which the linker drops because the poll always returns 0. `Sys_GenerateEvents` calls the
  empty `Sys_PumpEvents`. `hhMath::Pow` calls the library's `pow` directly.
- `idCmdSystemLocal::ExecNow_f` runs each line through `BufferCommandText( CMD_EXEC_NOW, line )`, and `Vstr_f` stands behind it.
- Open: `DrawQuad`, `CloseVideo`, `DrawFullScreenQuad` and `BeginShadowPass` stand a pass later in retail than ours. All four reach
  `D3DDevice::SetRenderState`, whose copy belongs to `draw_common.obj`, but so do functions that stand right.

### What callers do to a function's own code

The linker looks at all calls of a function before it compiles it, so a stand-alone copy can differ because of a caller:

- `WriteProfileInt` reads the pointer again after the store when a caller passes its own parameter through a reference cast:
  `WriteProfileInt( (byte *&)buffer, 6, size )`. With that it is equal, and so is `WriteProfileSettings`.
- `vxPakMap::AddFile( const char *, unsigned int )` keeps the test `cat < 6` only if one call that can be reached passes a category the
  linker does not know. With such a call it is equal. All 172 calls in retail end up with constants, so it must be one that is folded late
  or removed. Tried: a variable, `cat++`, an inline helper, a caller that is dropped (no effect), loops over a table (break the caller).
- `idMath::Sqrt` is `__fsqrts( x )`: `sqrt( x )` or `sqrtf( x )` lose 120 equal functions. `Floor`, `Ceil` and `Rint` make no difference
  between `floorf` and `floor`.
- `tools/permute.py` must run without `-x` for functions whose `this` the linker folds to a global (`vxRenderDevice`, `vxSaveGame`, ...):
  exported, `UnlockDynamicBuffers` starts at 169 differences instead of 1. The searches before 2026-12-25 used `-x` for all of them.
- `idGameLocal::InitFromSaveGame`: the two swapped operands are in the list copy of the inlined `idMapFile` constructor. Ten natural
  forms of the function (loop variables, the strings at its end, the dictionary's place) leave them or do harm.
- `vxRenderDevice::UnlockDynamicBuffers`: about 600 forms of the three blocks (shared or own total, operand order, references, an inline
  percent function) leave the one swapped operand in the vertex block.

### Registers that rotate: look at the control flow

Block frequencies decide the order in which registers are given out. When a function differs from retail only in registers, the cause is
more often a branch written another way than a missing variable. These closed four functions and brought three closer in one afternoon:

- `vxSaveGame::PollSlotNames`: `if ( damaged ) { ... } else { ... }` with a common tail, not an early `continue`.
- `vxLoadScreens::Load`: end of file and end of line are two branches with the same statement; the compiler joins them again.
- `vxLive::JoinMatch`: `XUserSetContext` stands in both branches, not behind them.
- `vxLive::ListResults`: `if ( best ) { if ( better ) keep } else { keep }` instead of `!best || better` (78 registers to 1).
- `vxSaveGame::PollLeaderboard`: every overlapped result is named, and the first state tests like the others (6+10 to 0+4).
- `tools/permute.py -k flow` tries these forms at random in a small link. `tools/flowmulti.py` tries every single one, for all open
  functions in the same whole-program links: 827 variants of 62 functions took 60 links.

Four others needed the original's own lines back: `eyeOffset.z` and `expBounds[1].x` instead of an index (`UpdateAnimationControllers`,
`GetObstacles`), `errorList.AddUnique( errorMessage )` (`idCommonLocal::Error`), and the front test before the back in
`idBounds::PlaneDistance` (`R_CalcPointCull`). `LegalScreen` binds its textures in place, without an inline function.

Tried without effect: `ReadMMIOXMA`, about 60 forms of its exits; `ResolveOrigin`, 30 forms (two stack slots are swapped);
`PollLeaderboard`, 30 forms of its sort and up to 48 more variables; `ListFiles`, own or shared counters per loop (3 to 9 swaps);
`vxPak::AddFile`, all 16 orders of its counters (the present one is best); `PrecacheImage`, 10 more forms of the test.

### Brackets in float expressions, and functions that already have the 2006 source

Eight open functions had exactly the source of the finished 2006 decompilation and still differed, so the cause had to be in the inline
functions they share. It was, in our own Xenon branches of these:

- `idPluecker::FromLine` and `FromRay` bracket every product (`( a * b ) - ( c * d )`), and the differences are cast to float.
  `PermutedInnerProduct` is id's own line without brackets. That closed `ContentsTrm`, `RayIntersection`, `CollisionBetweenEdgeBounds`,
  `Rotation180` and `TranslateTrmEdgeThroughPolygon` and took most differences out of `Translation`. Rewrites of ours in three collision
  functions went back to id's lines.
- `idVec3::ToNormal` names the squared length, as `Normalize` does (`hhCreatureX::Think`, 12 KB).
- Brackets seem to matter in float expressions only: 97 bracket variants of `PollLeaderboard`, which has none, gave the same code.
- `permute.py -k paren` and `flowmulti.py -k paren` add and remove such brackets.

All remaining rewrites of the control flow were tried on the two menu handlers (`HandleMainMenuCommands`, `HandleSaveGameMenuCommand`), and up to 60
rewrites of declarations, types and expressions on `ListResults`, `ReadJoin`, `ListFiles`, `PollLeaderboard`, `ResolveOrigin`, `MountContent`, `vxPak::AddFile` and
`InitFromSaveGame`: no gain.

Tried without gain after that: 11 mixtures of whole bracket styles in 28 float functions and every single bracket in 21 of them;
about 25 forms of the string pool against `idDict::Copy` (there, extra variables make it worse, so retail had fewer); for `Translation` about 24 forms,
`idWindow::Time` 26, `HandleEvent` 40, `SetupTransforms` 25, `InitFromSaveGame` 18, `RotateTrmEdgeThroughPolygon` 186. After a header change,
recompile what uses it into `build/obj` and `build/objsnap`, or small links take the old inline from another object.

### Hundreds of candidates in one link (2025-12-25 and 26)

A further member function `Name_k0001` with the same body comes out of the whole-program link exactly like the original, for 41 of the 50 open
functions tried. So one link of two to four minutes can test hundreds of forms at once:

- `tools/cloneclimb.py` climbs on all open functions this way: 104,666 candidates in 113 links and 2.5 hours.
- `tools/clonetest.py` tests forms written by hand, or every combination of some changes. Use it to reduce a find to what is needed.
- It does not work where the linker folds `this` or a parameter because it knows all callers (`PollLeaderboard`, `ReadProfileSettings`,
  `UnlockDynamicBuffers`, `ResolveOrigin`, `BoundsInAreasStack`, `UploadCubeTexture`, `SetModelViewMatrix`), unless `CALLS` names a statement that calls the
  original. `LoadingScreenThread` and `R_CreateShadowVolume` change when clones are present.
- `vxPlayerList::SetTalking` is equal as a clone. Its source is right; only a caller that retail had is missing.

Closed with it: `ListResults` (the ping quality is unsigned) and `GuiTrace` (the kind of model is named, the trace stands inside a test of `hModel`).
`ParseMesh` is equal with `0 > count` and `count > i`; nobody writes that, so it is not in the source, and the search no longer turns comparisons around.

`RotateTrmEdgeThroughPolygon` needs three or four more named values than the 2006 source has. The four in our source are used, but which ones retail had is a
guess; three different sets give the same code. A shared inline function could be the real reason.

`idBounds::PlaneDistance` adds the corners before it loads the plane, and names every value. That brought `R_CreateShadowVolume` from 17+19 to 0+1.
Fourteen other namings are equal or worse.

Counting the missing names (`tools/missing.py`, extra locals as clones, for measuring only):

- The place in the function hardly matters, only the number. `HH_DeformWindBlast` needs four more names than the 2006 Mac source: every choice of four out
  of five values it computes gives retail's code, three or five do not. So the number is certain and the choice is a guess (`maxs` is in the Windows source).
- `InitFromSaveGame` needs exactly 16 or more (15 are not enough), `MountContent` 23 or more, `ReadJoin` 13 for one of its three swaps. That is too many for
  names of single values; loop variables of their own in `InitFromSaveGame` give other code (126 instructions).
- `ParseMesh`, `GenerateCubeImage`, `CreateOverlay`, `PollLeaderboard` and `ProcessUnreliableServerMessage` do not react to up to 56 more names. Their cause is another.
- 432,000 candidates of ordinary rewrites (declarations, control flow, brackets, component access, order of operands) for 49 functions closed only
  `UnlockDynamicBuffers` after `ListResults` and `GuiTrace`. More of the same is not worth the time.

### The unidentified rest of retail's code

`tools/coverage.py` listed 49 unidentified functions with 2,948 bytes. Most were rows that hold several small leaf functions, because the function table has no
entries for those. Cut apart by hand (`config/cuts.txt`), they are functions we have, library code, or static initialisers. What is left:

- `Sys_ReturnGamepadEvent` (0x82742930, 48 bytes) was hidden in such a row and never counted as open. Ours computes the same in another order. Our source is
  right for `idUsercmdGenLocal::Keyboard`, which has it inlined; a form with a local pointer to the pad comes closer here (4+6 instead of 6+7) but loses `Keyboard`.
- 0x8241A0F0 (8 bytes, returns its third argument, in `vxSoundEmitter.obj`) and 0x826095A0 (20 bytes, calls the first virtual function of its second
  argument, in `Anim_Blend.cpp` between `ClearForceUpdate` and `ANIM_GetLength`). Nothing points to them or calls them, so retail inlined them everywhere
  and their names are lost.

### `RB_ARB2_DrawInteraction`: what the copies must be

About 90 forms as clones (2025-12-26). Retail copies the constants word by word with direct offsets, and every word gets the next free register, as in
`R_ReferenceStaticTriSurfVerts` (member assignments of integers). Ours: assignments of `idVec4` or `memcpy` compute the addresses first; integers through pointers,
references or struct members use `r11` for every word; floats give retail's registers for everything else (4 differ) but load with `lfs`; pairs copied as 8 bytes
give `ld` and `std`. The device through a pointer or through its public members makes no difference.

### String order gives the source order (2025-12-26)

The compiler emits a string literal where a file mentions it first; the linker keeps one copy, in the first object of the link that has it.
So the literals of an object stand in retail in source order: function after function, statement after statement (the last argument of a
call first). Tables with initialisers come first. A function that the linker drops counts too: its own strings are gone, but the ones it
shares show where it stood.

- `tools/mentions.py file.cpp` checks a file against that in a second, without compiling. `tools/strorder.py` does it on a link,
  `tools/rdiff.py` aligns the two read-only sections, `tools/rstr.py` prints a stretch of strings, `tools/order06.py` compares a file's
  function order with the 2006 source.
- `tools/sidelist.py file.cpp` prints the functions of an object in the order of the code section, retail beside ours, with their places
  in our file. Together with the strings this gave the order of `vxRenderDevice.cpp`, `vxLive.cpp`, `vxLiveLobby.cpp`, `vxPak.cpp`,
  `vxStats.cpp`, `Session.cpp` and `Session_menu.cpp`.
- The order alone decides single registers: `LoadingScreenThread` was equal with one arrangement of its file and is one register off with
  another. "Needs n more named values" therefore does not mean that n names are missing in that function.
- What the strings showed: the 360 version has no `SetMachineSpec`, no render demo functions in the GUI and the renderer, no
  `ProcessPrintMessage` and `ProcessServersListMessage`, no `R_EnvShot_f`, no `AddCompressedImage`. `Com_ExecImageQuality_f` sets the
  image cvars without looking at a quality. `GetNETServers` still has the PC code behind its `return`.
- `win_wndproc.cpp` and the PC's scan table in `win_input.cpp` are still there, unused. The pad tables belong to `Session_menu.cpp`.

### Inline functions are visited last

The linker visits the inline functions of an object after all its ordinary ones (tested with a small program; it holds for headers that
are not in the precompiled header). A caller of such a function comes one round later. That tells from retail's order whether a helper is
inline: `vxSoundChannel::Pause` and `Resume`, the frustum surface of `R_DeriveLightData` are written out in their callers,
`GetCurrent44kHzTime` is an ordinary function.

The linker also inlines only a part of a function: the first test and its short branch go into the callers, the rest stays behind under the
same name. `vxSoundSystem::GetCurrent44kHzTime` is id's one function, though retail's copy has only its second branch.

### The linked file

`build/link/all_ref.exe` is a complete Xbox 360 executable (the linker writes the XEX itself). It links with 308 unresolved names, but no
function that is left in it uses one. Retail's header gave three more settings: a stack of 1 MB (`/STACK:0x100000,0x100000`), a debug
directory with the path of its PDB, and the title ID, which stands in the source through `xtitleidbegin.h`. `tools/pehdr.py` prints both
headers and section tables. It boots in Xenia (see "First run" below).

### More about read-only data (2026-12-26)

- **Tables and functions that mention the same strings.** A table with strings puts them before the strings of all functions of its file, last
  one first, whether it is `static`, `extern`, a class member, local to a function or in a template. A local `const` array that is not `static`
  mentions them where it stands, in order, but is built on the stack. If a function *before* the table already mentions them, they stand there,
  in its order. So the level names of `vxStats.cpp` (0x82081A88, in the order of the table) prove a dropped function that mentions them.
- **Header tables with `__declspec(selectany)`** (`D3DPRIMITIVEVERTEXCOUNT`) stand at the *end* of the strings of the first object that uses them.
  Retail's stands behind the strings of `tr_render.cpp`: something there uses `DrawPrimitiveUP` without leaving code. The source has it, as an
  inference, behind the counting in `RB_DrawElementsImmediate`. This also links Direct3D's `draw.obj` before its `shader.obj`, as in retail.
- **Folded constants.** `/OPT:ICF` also folds equal read-only constants: `static const float` values, the pool constants of the generated code and
  those of the libraries. Which copy stays depends on all of them together. Retail kept 20.0 and 90.0 of `hhProjectileCrawlerGrenade::
  Event_Collision_Bounce`, ours keeps the libraries' copies. That says nothing about the source.
- **Code that is compiled but folded away** still shows in the strings: "Ready" and "Not Ready" in `UpdateTeamScoreboard` (the warmup branch).

### Links on a second machine

`tools/remote.py` runs the test links on a Linux machine with wibo; the result is the same byte for byte except for the time stamp. wibo cannot
make precompiled headers, so compiling stays on Windows. `tools/placesearch.py` uses the speed: one link tries one arrangement for every file at once.

### What closed twenty functions in one day (2026-12-26)

- **Accessors.** An inline getter used everywhere (`GetName()`, `GetSize()`, `GetLocalRow()`), an implicit `idStr` conversion instead of
  `.c_str()`, a setter like `SetName( "..." )`, or a reference instead of a copy moves operands that dozens of additional locals do not. The
  counts "needs n more names" were misleading. Change all uses at once: one alone often shows nothing.
- **Lines written out by hand that are a call.** Look for stores in another order than ours, for the same few lines in two functions, and for
  the functions `tools/dropped.py` lists. `SetColorMask` closed `LoadingScreenThread` this way.
- **`this` or the global.** When a function gets a new caller, its own copy may stop using the global `renderDevice`; name the global in it.
- **`void`.** If all operations match but the registers are odd, the function may return nothing (`Sys_ReturnGamepadEvent`).
- **Real errors hid behind small differences:** swapped portal origins in `ResolveOrigin`, a wrong trace mask in `DetermineAimAxis`, the wrong
  clock in the loading screens, `memset` for `XMemSet`. `tools/bigconst.py`, `tools/libcalls.py` and `tools/memcalls.py` now find such cases.
- **`static ID_INLINE`** leaves a copy of the function in the image, plain `ID_INLINE` does not.
- **Many clones in one link** change what is inlined in large functions; check that the unchanged clone still scores like the original.
- **Vector code:** the order in the source decides everything; load and shift one vertex completely before the next, read indexes into `int`
  variables first (`DeriveTangents`).
- **A loop that constructs a small local array** is unrolled unless the element's constructor contains control flow that disappears late.
- **The result of a call inside `FAILED()` or an `if` has a name** (`HRESULT hr = ...`): that changed registers in a loop before the call
  (`vxVideoTexture::Draw`). A result that can never fail still counts when it is tested (`UploadCubeTexture`).
- **A constant loaded too early** can mean that an expression stands twice in the source, for two variables with the same value: the text of the
  start screens has an x of its own (`StartupScreenThread`, `MapLoadingScreenThread`). Earlier notes that no order of the layout works are void.
- **Our own `_XENON` changes can be the error:** `InitFromSaveGame` closed when id's lines came back in `idMultiplayerGame::Precache`.
- **One inline function for the pair of calls** that switches something on and off keeps the last call out of line, as in retail
  (`RB_SetPolygonOffset`). A copy with a count (`SetVertexConstants`) gives word copies where a fixed size does not.

### Order of functions: what small test programs showed (2026-12-26)

- Inline functions of a .cpp file, and of headers outside the precompiled one, are visited after the ordinary functions of the object, last definition
  first. A helper that has to be ready early therefore stands behind its users.
- Inline functions from the precompiled header, templates and generated functions come before the ordinary ones.
- An inline function that several objects share belongs to the first object in link order, which is visited last: even an accessor such as
  `ToFloatPtr()` or `operator[]` can cost its user a round.
- Functions packaged one by one follow the order of the includes and of the class body.
- A function that a live function mentions stays in the image, even if it is empty or inlined everywhere. The tiny functions of retail are calls
  that id's code makes and that do nothing here (`ValidatePureServerChecksums`, `Sys_DoPreferences`, `GL_CheckErrors` and others).
- `tools/codealign.py` compares the order of all functions by code alone. After this work 5 of our own functions with a name stand elsewhere.

### Variables: how the last ones came to their place

- Data goes in link order; a small variable takes the first gap that fits. So look for one missing or misplaced variable before the first shift:
  `nextChannel` (a file static, not a function static) explained the whole group from 0x82994AC0 to 0x829963E0.
- A function's static variable stands behind the type descriptors, its static constants among its strings.
- An object without a precompiled header keeps every header constant. One with a precompiled header keeps only those it mentions.
- Retail holds data of files that have no code there: the variables of `preyengine/lwo_export.cpp` behind `tr_hhdeform`.
- `tools/datacheck.py` compares the contents of the initialised data word by word.

### `RB_STD_T_RenderShaderPasses` and the vertex constant setter (2026-12-28)

- Its last differences sit in the loop over `vertexParms`, where `SetVertexShaderConstant( 18 + i, parm, 1 )` is inlined. With
  `device->SetVertexShaderConstantF( ... )` in the setter, the form of the pixel setter, the function goes from 13+55 (one instruction too many)
  to 6+2 at the right length. The same form costs `RB_ARB2_CustomDrawInteraction` one swapped operand in its own copy of that loop, and that
  function matches only through `GetDevice()`. Calling `GetDevice()->SetVertexShaderConstantF` directly from the loop does not help (16+55).
  Under the `device->` form, six loop forms in each of the two functions change nothing for the better. Not applied.

- `idDeviceContext::DrawStretchPic` (7+47 in a whole-program link): what is left sits in the loop over the alien copies. Retail multiplies
  `scale * alienOffset.x` where every idVec3 operator gives `x * scale`. Writing the three products out, `Set()`, a named index base, `4 * pass`,
  `index[k] = index[k] + pass * 4` and moving the offset behind the index lines are all worse or equal.
- Second attempt (w6, branch `backup/w6-passes`, c8b9f4a8, not merged): the function becomes equal in a whole-program link, with nothing
  lost, but only together with changed setters (`SetRenderState`, `SetBoolConstant` through `GetDevice()` and a reference, setters that pass
  on the member just set, one `GL_TexEnv` case per mode, an `HRESULT` test with a warning in `SetVertexShaderConstant`). Some of it is
  invented (the other `GL_TexEnv` modes, the warning text), and it moves about 25 functions a linker round too late, so main keeps the old form.
  The likely culprit for the order is the extra `GetDevice()` call; a form without it was not found yet (`build/w6noacc.py` in w6).
- Finding: the order of the last sums depends on how many temporaries the compiler numbered in the whole function, including code that
  disappears later. Measured with dead statements (for testing only): the pattern repeats about every 204 of them. Inline Direct3D
  `SetRenderState` (a large switch), `HRESULT` tests, folded `switch`es and extra accessors cost many temporaries.
- `DrawStretchPic`: the seed without a name and `const idVec3 &offset = spline.GetValue( splineOffset )`, both as in the Windows version,
  take it from 7+47 to 7+43 in a whole-program link (local branch `backup/w11-drawstretchpic` in the w11 copy, not verified by a full build).
- `R_CreateShadowVolume` (0+1) becomes equal when an otherwise unused field of `newTri` is read between `R_AllocStaticTriSurf()` and the
  store to `numIndexes`. That was filler and is not kept; a real reference to such a field is probably missing there.

### `TraceTrmThroughNode`, third attempt (2026-12-28)

- 0+26 in a whole-program link. The function and its four inlined tests are id's text line for line (Mac 1.2, Doom 3); nothing is left to put back.
- `cm_polygon_t *poly = pref->p;` before the inlined `TestTrmInPolygon` turns 0x82903788 to retail's order; one more inline function around
  the rotation call turns 0x82904040. Both together give retail's pattern there, but other places then differ.
- The first dot product of the translation (0x82903C50) decides about 90 float registers at once: judge candidates by independent decisions,
  not by register counts.
- About 6,500 combinations of prefetch and loop forms (681 different results): best 11 with an unbelievable choice of loop variables, uniform
  forms 15 to 18. ~55 forms of `IntersectsBounds`, ~45 of `FromLine`/`FromRay`, xboxmath forms of `PlaneSide`/`PlaneDistance`: none closes it.
- Lead: `RotateTrmEdgeThroughPolygon` with id's own lines (no guessed names) is 0+10 and becomes 0+0 with one more float name in
  `IntersectsBounds`, while `RotateTrmVertexThroughPolygon` and `CollisionBetweenEdgeBounds` stay equal. A wrong shared inline function could
  explain both functions; no natural source line for it is known. Scripts: prey360-w4/build/q10.py, z6.py, z1.py.

### Open points for the final image

- Done since the last list: `WriteTGA` (a call behind `return` in `DumpTexture`, inferred), `SetRenderView` (before `RenderScene`), the empty
  functions that id's code still mentions, and the static functions of the Direct3D header in the render device.
- Five functions of one instruction still have no source: 0x82740740 (`return 0`, first in vxAudioHardware.obj, before
  `idAudioBufferXenon::GetCurrentPosition`), 0x82746838 (`return 0`), 0x82746840 and 0x82746848 (empty, all three behind
  `vxRenderDevice::ReleaseQuadBuffer`), and 0x82748598 (empty, behind `ResolveTo`). Retail has no call, branch or pointer to any of them,
  so their names are unknown. Their bytes match other functions, which is why `coverage_all.txt` names them "a copy".
- Done as well: `AllocImage` (Image_init.cpp has tr_local.h in front of `#pragma hdrstop`, inferred from the order alone), `GetSettings`
  (AASReach.cpp in the link), the level names of `vxStats` (no dropped function: `LevelStarted` and its table stand behind `LevelCompleted`),
  `cameraTarget` and vxLive's name table of 36 bytes. `SendVersionCheck` and `CheckNewVersion_f` are back in place, which costs the main
  menu handler one register difference (0x827FEE44).
- In the engine and renderer range (0x82610000-0x82910000) only the five functions above still stand elsewhere.
- Done: the constant 1.0594631 is `idMath::Pow( 1.0594631f, semitones )` in `vxSoundChannel::StartVoice`; the linker folds the constant
  first argument into `idMath::Pow`. That needs `powf` in `ApplyGamma` and in `idPolynomial::GetRoots3` (the latter INFERRED from the
  constant's place alone; `pow( float, float )` fits as well). The pi/2 row came from `Trig_Xenon.cpp` writing an unused table entry as a
  double; it is stored as bits now (INFERRED). From 0x82056000 on no row of `tools/rdiff.py` comes from our source; what is left are choices
  between equal library constants, padding and the debug GUID.
- The five one-instruction functions are the only missing functions left in the engine and renderer code.
- An inline function is generated with the first object in link order that mentions it, even if only a dropped function there does, so a
  pooled constant's place can point to a file with no code in the image.
- Lessons: a function one round late because of an inline function from a header may need that header in front of `#pragma hdrstop`;
  before assuming a dropped function names some strings, look for a live one that names them in the same order; code behind a `return`
  still moves a function a round later, so check `tools/codealign.py` after adding such lines.
- Which of several equal copies the linker keeps in Microsoft's libraries changes from build to build.
- Example of that: retail keeps the float constants 20.0 and 90.0 among the strings of prey_projectilecrawlergrenade.obj (0x820D8B5C,
  loaded by the crawler grenade's and the vehicle's collision code), ours takes the equal copies of d3d9's scaler.obj and xmedia's
  effects_wmv.obj. Three rows of `tools/rdiff.py` come from this alone.
- The XEX header lacks retail's game ratings and media settings; title resource, version and LAN key are in.

### First run (2026-12-28)

- `build/link/all_ref.exe`, copied next to the retail game data as `ours.xex`, boots in Xenia Canary (build 02d2cb5) to the PRESS START screen,
  the same picture as retail's `default.xex` at the same time. Xenia's log shows the same order of module loads, threads and file lookups.
- Loading Last Call crashed Xenia until the XEX had retail's title resource "545407E0" (the SPA: title name, achievements, strings).
  The retail-like link now takes it with version 0.0.0.3 and the LAN key through `/XEXCONFIG`; with it Last Call loads.
- Still different in the header: the game ratings and the media settings (retail: XGD2 disc only, with a media ID).
- Not tested yet: playing through a level, saving.
