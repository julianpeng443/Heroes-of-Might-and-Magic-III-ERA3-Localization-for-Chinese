# -Heroes-of-Might-and-Magic-III-ERA3-Localization-for-Chinese
Heroes of Might and Magic III ERA3 Localization for Chinese

To enlarge Chinese Font Characters display on Game Screen.

Small font: Changing Pixel size from 10x10 to 12x12.

Medium font: Changing Pixel size from 12x12 to 16x16.

How to compiler
1. Download WinLibs Win32 (i686) from https://winlibs.com
2. Execute g++.exe -m32 -shared -O2 -static -static-libgcc -static-libstdc++ dllmain.cpp H32GameFunction.cpp TextOut.cpp -o wogcn.dll -luser32
   from command mode.

Installation
1. Install Heroes of Might and Magic III ERA3 and Chinese localization Mod via Heroes Launcher(https://github.com/HeroesLauncher/heroeslauncher/releases).
2. 



All Credit belongs to ethernidee (https://github.com/ethernidee/era) provides pascal source to convert to C++.
