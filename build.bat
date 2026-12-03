@echo off
setlocal enabledelayedexpansion
if "%~1"=="" (
  echo Usage:  build.bat  ^<task-folder^>
  echo Example: build.bat  02_回形针计数
  exit /b 1
)

cd /d "%~dp0%~1" || exit /b 1

rem ---------- 找 cmake：优先 PATH，找不到就用 VS2022 自带的 ----------
set "CMAKE_EXE="
for /f "delims=" %%i in ('where cmake 2^>nul') do if not defined CMAKE_EXE set "CMAKE_EXE=%%i"
if not defined CMAKE_EXE (
  for %%E in (Community Professional Enterprise BuildTools) do (
    set "TRY=C:\Program Files\Microsoft Visual Studio\2022\%%E\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if exist "!TRY!" set "CMAKE_EXE=!TRY!"
  )
)
if not defined CMAKE_EXE (
  echo [ERROR] cmake not found. Install CMake, or run it from VS2022's built-in CMake.
  exit /b 1
)
echo cmake: %CMAKE_EXE%

echo [1/2] configure...
"%CMAKE_EXE%" -S . -B build -G "Visual Studio 17 2022" -A x64 -DOpenCV_DIR=D:/opencv/build || exit /b 1
echo [2/2] build...
"%CMAKE_EXE%" --build build --config Release || exit /b 1

echo.
echo Build OK -^> build\Release\main.exe
endlocal
