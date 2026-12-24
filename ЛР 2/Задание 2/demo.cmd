@echo off
setlocal
cd /d "%~dp0"
if not exist demo-output mkdir demo-output
for %%m in (sync async) do (
    bin\LogMerge.exe %%m 8 2 demo-output\%%m.txt examples\a.txt examples\b.txt examples\empty.txt || exit /b 1
    fc /b examples\expected.txt demo-output\%%m.txt >nul || exit /b 1
)
type demo-output\async.txt
echo Both output files match examples\expected.txt byte for byte.
exit /b 0
