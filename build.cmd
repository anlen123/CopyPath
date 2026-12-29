@echo off
setlocal
cd /d "%~dp0"
for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath') do set "VSROOT=%%i"
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 || exit /b 1
if not exist work mkdir work
if not exist outputs mkdir outputs
set "url=https://api.nuget.org/v3-flatcontainer/microsoft.windowsappsdk/1.6.240923002/microsoft.windowsappsdk.1.6.240923002.nupkg"
if not exist work\sdk.zip (
 curl.exe -fsSL "%url%" -o work\sdk.tmp || curl.exe -fsSL -x http://127.0.0.1:7892 "%url%" -o work\sdk.tmp || exit /b 1
 move work\sdk.tmp work\sdk.zip
)
set "web=https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.2651.64/microsoft.web.webview2.1.0.2651.64.nupkg"
if not exist work\generated.ok (
 if not exist work\lib\Microsoft.Web.WebView2.Core.winmd (
  curl.exe -fsSL "%web%" -o work/web.zip || curl.exe -fsSL -x http://127.0.0.1:7892 "%web%" -o work/web.zip || exit /b 1
  tar -xf work/web.zip -C work lib/Microsoft.Web.WebView2.Core.winmd || exit /b 1
 )
 tar -xf work/sdk.zip -C work include lib/uap10.0 lib/uap10.0.18362 runtimes/win-x64/native/Microsoft.WindowsAppRuntime.Bootstrap.dll lib/win10-x64 || exit /b 1
 cppwinrt -in work/lib/uap10.0 -in work/lib/uap10.0.18362 -in work/lib/Microsoft.Web.WebView2.Core.winmd -ref sdk -out work/gen || exit /b 1
 echo ok>work\generated.ok
)
copy /y work\runtimes\win-x64\native\Microsoft.WindowsAppRuntime.Bootstrap.dll outputs\ >nul
cl /nologo /std:c++20 /EHsc /utf-8 /O1 /MT /bigobj /Iwork\gen /Iwork\include /Fowork\ /Feoutputs\PathPaste.exe main.cpp /link /subsystem:windows /MANIFEST:EMBED /MANIFESTUAC:"level='highestAvailable' uiAccess='false'" work\lib\win10-x64\Microsoft.WindowsAppRuntime.Bootstrap.lib windowsapp.lib user32.lib shell32.lib advapi32.lib ole32.lib comctl32.lib windowscodecs.lib gdi32.lib
