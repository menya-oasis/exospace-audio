#!/bin/sh
# Builds ExoSpacePC.exe on Linux with clang + lld-link (no Windows SDK, no C runtime). Needs: clang, lld-link, llvm-dlltool, llvm-rc.
set -e
cd "$(dirname "$0")"
B=build; mkdir -p $B
cat > $B/kernel32.def <<'E'
LIBRARY kernel32.dll
EXPORTS
GetCommandLineW
ExpandEnvironmentStringsW
GetFileAttributesW
CreateDirectoryW
CreateFileW
ReadFile
WriteFile
FlushFileBuffers
CloseHandle
DeleteFileW
CreateMutexW
GetLastError
GetModuleFileNameW
CreateProcessW
WaitForSingleObject
Sleep
ExitProcess
E
printf 'LIBRARY ole32.dll\nEXPORTS\nCoInitializeEx\nCoCreateInstance\nCoTaskMemFree\nPropVariantClear\n' > $B/ole32.def
printf 'LIBRARY user32.dll\nEXPORTS\nMessageBoxW\nEnumWindows\nGetWindowTextW\nIsWindowVisible\n' > $B/user32.def
printf 'LIBRARY shell32.dll\nEXPORTS\nShellExecuteW\n' > $B/shell32.def
printf 'LIBRARY advapi32.dll\nEXPORTS\nRegCreateKeyExW\nRegSetValueExW\nRegDeleteValueW\nRegCloseKey\nRegOpenKeyExW\nRegQueryValueExW\n' > $B/advapi32.def
for l in kernel32 ole32 user32 shell32 advapi32; do llvm-dlltool -m i386:x86-64 -d $B/$l.def -l $B/$l.lib; done
llvm-rc /C 65001 /FO $B/res.res launcher.rc
clang --target=x86_64-pc-windows-msvc -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -fshort-wchar \
  -Wall -Wno-incompatible-library-redeclaration -c launcher.c -o $B/launcher.obj
lld-link /nologo /subsystem:windows /entry:start /nodefaultlib /out:ExoSpacePC.exe /dynamicbase /nxcompat /highentropyva \
  $B/launcher.obj $B/res.res $B/kernel32.lib $B/ole32.lib $B/user32.lib $B/shell32.lib $B/advapi32.lib
echo built ExoSpacePC.exe
