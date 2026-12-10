# VeraLoader

A DLL loader for Scrap Mechanic executables. The DLLs it loads depend on which executable started, so `ScrapMechanic.exe`, `ContentCompiler.exe` and the other tools can each have their own mods.

## Layout

```
Release/
  version.dll               <- VeraLoader
  DLLModules/
    ScrapMechanic/          <- loaded by ScrapMechanic.exe
      SM-Example.dll
    ContentCompiler/        <- loaded by ContentCompiler.exe
      SM-Example.dll
```

The folder name is the executable name without `.exe`. DLLs are loaded in alphabetical order, non-recursively. A missing folder means nothing is loaded for that executable. DLLs directly in `DLLModules` are **not** loaded.

When a folder exists, a `VeraLoader.log` is written into it on every start with the result for each DLL (`Loaded ...` / `FAILED ... (error N)`).

## How it works

VeraLoader is a `version.dll` proxy, the same approach as [Rivet](https://github.com/ReDoIngMods/Rivet)'s Doorstop. `ContentCompiler.exe`, `TileEditor.exe`, `ParticleEditor.exe` and `WorldBuilder.exe` import `version.dll` directly, and `ScrapMechanic.exe` gets it through `BugSplat64.dll`. `version.dll` is not a KnownDLL, so Windows loads the copy in the executable's directory before the one in System32.

All 17 exports (same ordinals as the real DLL) are forwarded: `proxy.asm` has one `jmp` thunk per function, jumping to the function of the same name in `System32\version.dll`, which `DllMain` loads and resolves first (`VerLanguageNameA/W` are forwarded to `KERNEL32` through `proxy.def`). Then the mod DLLs are loaded, still from `DllMain`, i.e. before the executable's own code runs.

Because the proxy is a plain `version.dll` next to the executables, it also gets loaded by other programs in that folder (e.g. the crash reporter); they have no `DLLModules/<name>` folder, so nothing happens.

## Installation

1. Copy `version.dll` into `Steam/steamapps/common/Scrap Mechanic/Release`.
2. Put mods in `DLLModules/<ExeName>/`. Mods that were in `DLLModules` for SM-DLL-Injector go into `DLLModules/ScrapMechanic/`.
3. Remove SM-DLL-Injector (restore the original `vcruntime140_1.dll` by renaming `vcruntime140_1_.dll` back), otherwise the DLLs directly in `DLLModules` are still loaded by it.

## Building

Open `VeraLoader.slnx` in Visual Studio (v145 toolset, MASM build customization), select `Release | x64` and build. The output is `version.dll`.

## AI disclosure

This repository (the code, project files, and this README) was made entirely by Claude Sonnet 5.5.
