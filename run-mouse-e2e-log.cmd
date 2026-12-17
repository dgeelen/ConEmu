@echo off
rem Launch the dev ConEmu running claude-deck with a known-content session
rem and mouse logging on, for test/mouse_e2e_driver.py (native py) to sweep
rem synthetic clicks. Uses throwaway state/log files under /tmp so the real
rem claude-deck state is untouched.
rem
rem -cur_console:p is essential: it declares xterm-protocol input for the
rem tab (te_xterm), without which ConEmu never translates mouse events into
rem SGR reports no matter what DECSET modes the application enables.
setlocal
"C:\source\tmp\ConEmu\Release\ConEmu64.exe" -Log -LoadCfgFile "C:\source\tmp\ConEmu\Release\dev.xml" -NoSingle -NoQuake -run set CHERE_INVOKING=1 ^& set "PATH=C:\cygwin\bin;%PATH%" ^& "C:\source\tmp\ConEmu\Release\ConEmu\conemu-cyg-64.exe" -cur_console:p /bin/bash -lc "cd /cygdrive/c/source/claude-deck && ./build/claude-deck.exe -c 'bash test/mouse_probe_rows.sh' --no-resume --state-file /tmp/cd_mouse_e2e_state.json --log-file /tmp/cd_mouse_test.log --log-cats mouse; /bin/sleep 1"
endlocal
