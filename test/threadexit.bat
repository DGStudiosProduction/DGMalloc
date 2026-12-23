@echo off
rem Builds and runs ThreadExitTest (what ended threads leave behind). "threadexit.bat old": out\old.cpp instead (a copy of the test that includes another DGMalloc.cpp), without DGMALLOC_NO_RECLAIM_AFTER_EXIT
setlocal
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -prerelease -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cd /d "%~dp0"
if not exist out mkdir out
set D=/DNDEBUG /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DDGMALLOC_KEEP_ALIVE_ON_EXIT /DDGMALLOC_VALIDATE_FREELIST /DDGMALLOC_PREFETCH_FREELIST
if "%~1"=="" set D=%D% /DDGMALLOC_NO_RECLAIM_AFTER_EXIT
set S=ThreadExitTest.cpp
if not "%~1"=="" set S=out\old.cpp
cl /nologo /O2 /EHsc /std:c++20 /MT /LD /DTEST_DLL %D% /I..\third_party\mimalloc\include /I..\src /Foout\ /Feout\exitdll.dll %S% ..\third_party\mimalloc\src\static.c psapi.lib advapi32.lib >out\build.txt || (type out\build.txt & exit /b 1)
cl /nologo /O2 /EHsc /std:c++20 /MT %D% /Foout\ /Feout\exittest.exe ThreadExitTest.cpp out\exitdll.lib psapi.lib >out\build.txt || (type out\build.txt & exit /b 1)
start /b /wait /low /affinity C0000000 out\exittest.exe
echo EXIT %ERRORLEVEL%
