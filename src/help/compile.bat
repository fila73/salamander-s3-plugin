@echo off
rem Compiles the plugin help (English + Czech) with HTML Help Workshop.
rem Output: build\Release_x64\help\english\s3.chm and build\Release_x64\help\czech\s3.chm
rem (the layout of Salamander's help\<language>\ folders; copy both folders next to Salamander's help folder).
rem hhc.exe returns 1 on success and 0 on failure.
setlocal

set HHCEXE=%HHC%
if "%HHCEXE%"=="" set HHCEXE=%LOCALAPPDATA%\Programs\HTML Help Workshop\hhc.exe
if not exist "%HHCEXE%" set HHCEXE=%ProgramFiles(x86)%\HTML Help Workshop\hhc.exe
if not exist "%HHCEXE%" (
  echo Unable to find HTML Help Workshop ^(hhc.exe^). Set the HHC environment variable.
  exit /b 2
)

set HELPDIR=%~dp0
set OUTDIR=%HELPDIR%..\..\build\Release_x64\help

for %%L in (english czech) do (
  pushd "%HELPDIR%%%L"
  if exist s3.chm del s3.chm
  "%HHCEXE%" s3.hhp
  if not exist s3.chm ( popd & echo s3.chm was not created for %%L & exit /b 1 )
  if not exist "%OUTDIR%\%%L" mkdir "%OUTDIR%\%%L"
  copy /y s3.chm "%OUTDIR%\%%L\s3.chm" >nul
  del s3.chm
  popd
)

echo Help written to %OUTDIR%
endlocal
exit /b 0
