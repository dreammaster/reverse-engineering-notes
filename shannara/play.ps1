# Builds the Windows game and starts it. Saved games (shannara.sav, *.jnl) are kept in this folder.
$build = Join-Path $PSScriptRoot "..\temp\shannara\cm"
if (-not (Test-Path (Join-Path $build "CMakeCache.txt"))) { cmake -S (Join-Path $PSScriptRoot "src") -B $build -G Ninja }
cmake --build $build --target shannara_win_readable
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Start-Process -FilePath (Join-Path $build "shannara_win_readable.exe") -WorkingDirectory $PSScriptRoot
