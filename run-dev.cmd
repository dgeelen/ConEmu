@echo off
rem Launch ConEmu against an isolated config so it never touches the settings of
rem your day-to-day ConEmu instance.
rem
rem Usage:
rem   run-dev.cmd [target] [-cfg name] [extra ConEmu args...]
rem
rem   target = dev        (default) the freshly-built x64 ConEmu in Release\
rem            installed   your installed ConEmu, against the SAME config,
rem                        so you can compare settings behaviour build-vs-build
rem
rem   -cfg name = dev     (default) Release\dev.xml  - clean isolated config
rem               real    Release\real.xml - a snapshot copy of your settings
rem               live    %APPDATA%\ConEmu.xml - your REAL live settings
rem
rem   WARNING: -cfg live shares your real config and ConEmu writes it back on
rem   exit (window pos, any settings changes), so it affects your installed
rem   ConEmu too. Use -cfg real for a throwaway copy.
rem
rem Examples:
rem   run-dev.cmd
rem   run-dev.cmd installed
rem   run-dev.cmd dev -cfg real
rem   run-dev.cmd dev -cfg live
rem   run-dev.cmd installed -cfg real -run cmd.exe

setlocal
set "ROOT=%~dp0"
set "DEV_EXE=%ROOT%Release\ConEmu64.exe"

rem Override with set "INSTALLED_EXE=..." if your install lives elsewhere.
if not defined INSTALLED_EXE set "INSTALLED_EXE=%ProgramFiles%\ConEmu\ConEmu64.exe"

set "TARGET=dev"
set "FIRST=%~1"
if /i "%FIRST%"=="dev" ( set "TARGET=dev" & shift )
if /i "%FIRST%"=="installed" ( set "TARGET=installed" & shift )

set "CFGNAME=dev"
if /i "%~1"=="-cfg" ( set "CFGNAME=%~2" & shift & shift )

rem Collect remaining args; shift does not update %*.
set "ARGS="
:collect
if "%~1"=="" goto run
set "ARGS=%ARGS% %1"
shift
goto collect

:run
if /i "%CFGNAME%"=="live" (
	set "CFG=%APPDATA%\ConEmu.xml"
) else (
	set "CFG=%ROOT%Release\%CFGNAME%.xml"
)
if not exist "%CFG%" (
	echo [run-dev] config %CFG% not found - use -cfg dev, real, or live.
	exit /b 1
)

if /i "%TARGET%"=="installed" (
	set "EXE=%INSTALLED_EXE%"
) else (
	set "EXE=%DEV_EXE%"
)

if not exist "%EXE%" (
	echo [run-dev] %EXE% not found.
	if /i "%TARGET%"=="dev" echo [run-dev] Build x64 Release first.
	exit /b 1
)

rem For throwaway configs force a separate, normal window (-NoSingle/-NoQuake),
rem otherwise the launch would hand off to a running instance or hide as a
rem drop-down. For -cfg live we want a faithful daily-driver, so honor the real
rem config's single-instance/Quake behaviour instead (close your installed
rem ConEmu first so single-instance doesn't hand off and Quake hotkeys don't
rem clash). A trailing -Quake/-Single can still override either way.
set "FORCE= -NoSingle -NoQuake"
if /i "%CFGNAME%"=="live" set "FORCE="
start "" "%EXE%" -LoadCfgFile "%CFG%"%FORCE%%ARGS%
endlocal
