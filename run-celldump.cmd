@echo off
rem Run the wide_char_suite headlessly with per-cell dumping enabled in the
rem GUI (CONEMU_CELLDUMP). First arg: dump file. Second arg: extra suite arg.
setlocal
set "CONEMU_CELLDUMP=%~1"
set "PROBE_ARG=%~2"
"C:\source\tmp\ConEmu\Release\ConEmu64.exe" -LoadCfgFile "C:\source\tmp\ConEmu\Release\real.xml" -NoSingle -NoQuake -run set "PATH=C:\cygwin\bin;%PATH%" ^& "C:\source\tmp\ConEmu\Release\ConEmu\conemu-cyg-64.exe" /bin/bash -c "cd /cygdrive/c/source/claude-deck && /bin/python3 test/wide_char_suite.py --no-wait %PROBE_ARG%; /bin/sleep 3; exit"
endlocal
