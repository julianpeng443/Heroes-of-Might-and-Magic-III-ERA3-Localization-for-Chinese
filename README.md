# Heroes-of-Might-and-Magic-III-ERA3-Localization-for-Chinese
Heroes of Might and Magic III ERA3 Localization for Chinese

Purpose:

To enlarge Chinese Font Character's Size for Displaying on Game Screen.

Small font: Change Pixel size from 10x10 to 12x12.

Medium font: Change Pixel size from 12x12 to 16x16.

How to compile:
1. Download WinLibs Win32 (i686) from https://winlibs.com
2. Execute g++.exe -m32 -shared -O2 -static -static-libgcc -static-libstdc++ dllmain.cpp H32GameFunction.cpp TextOut.cpp -o wogcn.dll -luser32
   from command mode.

Installation:
1. Download Heroes of Might and Magic III ERA3 and Chinese localization Mod via Heroes Launcher(https://github.com/HeroesLauncher/heroeslauncher/releases).
2. Copy wogcn.dll, HZK12, HZK16 and HZK24 files to "Game Folder\Mods\Era Gaming Chn\EraPlugins"



All credit goes to ethernidee (https://github.com/ethernidee/era) for providing the source code, which was converted to C++.
