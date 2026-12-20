@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "DEVTOOLS=%%i"
)
if not defined VSCMD_VER call "%DEVTOOLS%\VC\Auxiliary\Build\vcvars64.bat"
if not "%errorlevel%"=="0" exit /b 1
if not defined VICE_SDK set "VICE_SDK=..\vicehook\template\SDK"
if not defined VICE_RUNTIME set "VICE_RUNTIME=..\vicehook-runtime\ViceHook.dll"
if not exist build mkdir build
set "FLAGS=/nologo /std:c++20 /utf-8 /EHsc /O2 /MT /W4 /WX /DNOMINMAX /DWIN32_LEAN_AND_MEAN"
cl %FLAGS% /LD /I"%VICE_SDK%\inc" src\plugin.cpp /Fobuild\plugin.obj /link /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT /OUT:build\GTAVIRealism.asi "%VICE_SDK%\lib\ViceHook.lib" User32.lib
if not "%errorlevel%"=="0" exit /b 1
if "%1"=="plugin" exit /b 0
cl %FLAGS% /I"%VICE_SDK%\inc" tests\rules.cpp /Fobuild\rules.obj /Febuild\rules.exe
if not "%errorlevel%"=="0" exit /b 1
build\rules.exe
if not "%errorlevel%"=="0" exit /b 1
cl %FLAGS% /DVICEHOOK_BUILDING /I"%VICE_SDK%\inc" tests\scenarios.cpp /Fobuild\scenarios.obj /Febuild\scenarios.exe
if not "%errorlevel%"=="0" exit /b 1
build\scenarios.exe
if not "%errorlevel%"=="0" exit /b 1
cl %FLAGS% /DVICEHOOK_BUILDING /I"%VICE_SDK%\inc" tests\power.cpp /Fobuild\power.obj /Febuild\power.exe
if not "%errorlevel%"=="0" exit /b 1
build\power.exe
if not "%errorlevel%"=="0" exit /b 1
cl %FLAGS% /DVICEHOOK_BUILDING /I"%VICE_SDK%\inc" tests\idle.cpp /Fobuild\idle.obj /Febuild\idle.exe
if not "%errorlevel%"=="0" exit /b 1
build\idle.exe
if not "%errorlevel%"=="0" exit /b 1
set "NET=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319"
"%NET%\csc.exe" /nologo /platform:x64 /target:winexe /optimize+ /utf8output /codepage:65001 /out:build\RealismConfigurator.exe /r:"%NET%\WPF\PresentationFramework.dll" /r:"%NET%\WPF\PresentationCore.dll" /r:"%NET%\WPF\WindowsBase.dll" /r:System.Xaml.dll /r:System.Windows.Forms.dll /resource:app\Window.xaml,Window.xaml /resource:build\GTAVIRealism.asi,GTAVIRealism.asi /resource:"%VICE_RUNTIME%",ViceHook.dll app\Configurator.cs
if not "%errorlevel%"=="0" exit /b 1
build\RealismConfigurator.exe --self-test
if not "%errorlevel%"=="0" exit /b 1
python package.py
