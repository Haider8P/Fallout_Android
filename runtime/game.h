/* Per-game names: this runtime is shared by the LEGO Batman and LEGO Marvel
 * ports, Skyrim and Oblivion. Build with -DGAME_MARVEL, -DGAME_SKYRIM or
 * -DGAME_OBLIVION, -DGAME_FALLOUT3 or -DGAME_FALLOUTNV (default is Batman).
 * Fallout: New Vegas is built with BOTH -DGAME_FALLOUTNV and -DGAME_FALLOUT3:
 * same engine, so it shares every Fallout 3 behaviour (controls, GPU report,
 * prefs seeding, input) and only the names below and the module list differ. */
#pragma once
#if defined(GAME_FALLOUTNV)
/* Fallout: New Vegas (Gamebryo, D3D9, DirectSound, XInput + DirectInput).
 * Recompiled besides the exe: d3dx9_38 (with its built-in shader compiler),
 * binkw32, libvorbis and libvorbisfile. Needs a DRM-free FalloutNV.exe. */
#define GAME_EXE       "FalloutNV.exe"
#define DLL_D3DX9      "d3dx9_38.dll"
#define DLL_EXTRA      "binkw32.dll"
#define GAME_WIN_DIR   "C:\\FalloutNV"
#define GAME_WIN_PREFIX "\\falloutnv\\"
#define GAME_TITLE     "Fallout: New Vegas"
#define GAME_PKG_DIR   "com.tj.fallout"
#define GAME_ESM       "FalloutNV.esm"
#define GAME_MYGAMES   "FalloutNV"
#elif defined(GAME_FALLOUT3)
/* Fallout 3 (Gamebryo, D3D9, DirectSound, XInput pad + DirectInput keyboard
 * and mouse). Recompiled besides the exe: d3dx9_42, D3DCompiler_42 (loaded
 * by d3dx9_42), binkw32, libvorbis and libvorbisfile. */
#define GAME_EXE       "Fallout3.exe"
#define DLL_D3DX9      "d3dx9_42.dll"
#define DLL_EXTRA      "binkw32.dll"
#define GAME_WIN_DIR   "C:\\Fallout3"
#define GAME_WIN_PREFIX "\\fallout3\\"
#define GAME_TITLE     "Fallout 3"
#define GAME_PKG_DIR   "com.tj.fallout3"
#define GAME_ESM       "Fallout3.esm"
#define GAME_MYGAMES   "Fallout3"
#elif defined(GAME_OBLIVION)
/* The Elder Scrolls IV: Oblivion 1.2.0.416 (2006, Gamebryo, D3D9, DirectSound,
 * DirectInput keyboard + mouse). Only d3dx9_27 and binkw32 are recompiled
 * besides the exe; audio is DirectSound (runtime/dsound.c), not XAudio2. */
#define GAME_EXE       "Oblivion.exe"
#define DLL_D3DX9      "d3dx9_27.dll"
#define DLL_EXTRA      "binkw32.dll"
#define GAME_WIN_DIR   "C:\\Oblivion"
#define GAME_WIN_PREFIX "\\oblivion\\"
#define GAME_TITLE     "Oblivion"
#define GAME_PKG_DIR   "com.tj.oblivion"
#elif defined(GAME_SKYRIM)
#define GAME_EXE       "TESV.exe"
#define DLL_D3DX9      "d3dx9_42.dll"
#define DLL_EXTRA      "binkw32.dll"
#define GAME_WIN_DIR   "C:\\Skyrim"
#define GAME_WIN_PREFIX "\\skyrim\\"
#define GAME_TITLE     "Skyrim"
#define GAME_PKG_DIR   "com.tj.skyrim"
#elif defined(GAME_MARVEL)
#define GAME_EXE       "LEGOMARVEL.exe"
#define DLL_D3DX9      "d3dx9_43.dll"
#define DLL_EXTRA      "D3DCompiler_43.dll"
#define GAME_WIN_DIR   "C:\\LEGOMarvel"
#define GAME_WIN_PREFIX "\\legomarvel\\"
#define GAME_TITLE     "LEGO Marvel Super Heroes"
#define GAME_PKG_DIR   "com.tj.legomarvel"
#else
#define GAME_EXE       "LEGOBatman.exe"
#define DLL_D3DX9      "d3dx9_35.dll"
#define DLL_EXTRA      "binkw32.dll"
#define GAME_WIN_DIR   "C:\\LEGOBatman"
#define GAME_WIN_PREFIX "\\legobatman\\"
#define GAME_TITLE     "LEGO Batman"
#define GAME_PKG_DIR   "com.tj.legobatman"
#define GAME_BATMAN 1
#endif
