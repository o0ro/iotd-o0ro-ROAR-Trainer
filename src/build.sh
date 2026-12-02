#!/bin/sh
# Builds roar.dll without the Windows SDK (clang + lld-link, import libs from .def)
set -e
cd "$(dirname "$0")"
mkdir -p out
printf 'LIBRARY kernel32.dll\nEXPORTS\nLoadLibraryA@4\nGetModuleHandleA@4\nGetProcAddress@8\nGetSystemDirectoryA@8\nGetModuleFileNameA@12\nVirtualProtect@16\nVirtualQuery@12\nGetPrivateProfileIntA@16\nWritePrivateProfileStringA@16\nCreateFileA@28\nWriteFile@20\nReadFile@20\nCloseHandle@4\nGetFileAttributesA@4\nGetPrivateProfileStringA@24\nlstrcmpiA@8\nGetCurrentProcessId@0\nGetTickCount@0\nCreateDirectoryA@8\nQueryPerformanceCounter@4\nQueryPerformanceFrequency@4\n' > out/kernel32.def
printf 'LIBRARY user32.dll\nEXPORTS\nGetAsyncKeyState@4\nGetKeyNameTextA@12\nMapVirtualKeyA@8\nGetForegroundWindow@0\nGetWindowThreadProcessId@8\nwsprintfA\n' > out/user32.def
llvm-dlltool -m i386 -k -d out/kernel32.def -l out/kernel32.lib
llvm-dlltool -m i386 -k -d out/user32.def -l out/user32.lib
# Export: DirectSoundCreate8 with ordinal 11 (the EXE imports DSOUND.dll by ordinal 11)
printf 'LIBRARY roar.dll\nEXPORTS\nDirectSoundCreate8=_roar_DirectSoundCreate8@12 @11\n' > out/roar.def
clang --target=i686-pc-windows-msvc -O2 -ffreestanding -fno-stack-protector -mno-stack-arg-probe -msse2 \
      -Wall -Wno-unused-parameter -c roar.c -o out/roar.obj
lld-link /dll /entry:DllMain /nodefaultlib /subsystem:windows /machine:x86 /safeseh:no /dynamicbase /nxcompat \
      /def:out/roar.def out/roar.obj out/kernel32.lib out/user32.lib /out:out/roar.dll
echo OK
