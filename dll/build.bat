@echo off
rem Builds PlayerFace.dll (32-bit) with zig cc.
rem Usage: build.bat [client system folder]   - the DLL and PlayerFace.ini are copied there when given (the ini
rem only when missing). The skin images (folder skin) are built into the DLL.
rem Needs: zig (https://ziglang.org). Set ZIG to the full path of zig.exe if it is not in the PATH.
rem The game loads the DLL once l2.exe imports it:
rem   py -3 tools\add_import.py <path to l2.exe>
if "%ZIG%"=="" set ZIG=zig
set CLIENT=%~1

cd /d "%~dp0"
echo [1/2] Compiling PlayerFace.dll...
%ZIG% cc -target x86-windows-gnu -O2 -std=gnu23 -shared -Iminhook\include -o PlayerFace.dll src\main.c minhook\buffer.c minhook\hook.c minhook\trampoline.c minhook\hde\hde32.c -lgdi32 -luser32 || goto :fail

if "%CLIENT%"=="" goto :done
echo [2/2] Copying to %CLIENT%...
copy /y PlayerFace.dll "%CLIENT%\PlayerFace.dll" || goto :fail
if not exist "%CLIENT%\PlayerFace.ini" copy /y PlayerFace.ini "%CLIENT%\PlayerFace.ini"

:done
echo [OK] PlayerFace.dll built.
exit /b 0

:fail
echo [ERROR] Build failed.
exit /b 1
