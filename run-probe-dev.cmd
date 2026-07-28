@echo off
rem Launch the dev ConEmu with the cygwin connector and run a probe script
rem non-interactively, so the connector write path (ExtWriteText) is exercised.
rem Usage: run-probe-dev.cmd <probe-script-relative-to-claude-deck>
setlocal
set "PROBE=%~1"
if "%PROBE%"=="" set "PROBE=test/run_probes.sh"
"C:\source\tmp\ConEmu\Release\ConEmu64.exe" -LoadCfgFile "C:\source\tmp\ConEmu\Release\dev.xml" -NoSingle -NoQuake -run set "PATH=C:\cygwin\bin;%PATH%" ^& "C:\source\tmp\ConEmu\Release\ConEmu\conemu-cyg-64.exe" /bin/bash -c "cd /cygdrive/c/source/claude-deck && /bin/bash %PROBE%; /bin/sleep 1; exit"
endlocal
