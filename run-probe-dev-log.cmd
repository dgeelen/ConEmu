@echo off
rem run-probe-dev.cmd variant with GUI logging enabled, for debugging probes.
setlocal
set "PROBE=%~1"
if "%PROBE%"=="" set "PROBE=test/run_probes.sh"
"C:\source\tmp\ConEmu\Release\ConEmu64.exe" -Log -LoadCfgFile "C:\source\tmp\ConEmu\Release\dev.xml" -NoSingle -NoQuake -run set "PATH=C:\cygwin\bin;%PATH%" ^& "C:\source\tmp\ConEmu\Release\ConEmu\conemu-cyg-64.exe" /bin/bash -c "cd /cygdrive/c/source/claude-deck && /bin/bash %PROBE%; /bin/sleep 1; exit"
endlocal
