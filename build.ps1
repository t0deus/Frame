param(
    [switch]$Tests,
    [string]$ZigPath = "$PSScriptRoot\.tools\ziglang\zig.exe",
    [string]$CachePath = "$PSScriptRoot\.tools\cache"
)
$flags=@()
$target="build/Frame.exe"
if($Tests){$flags=@("-DTEST_BUILD");$target="build/check.exe"}
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$env:ZIG_GLOBAL_CACHE_DIR=$CachePath
$zig=$ZigPath
New-Item -ItemType Directory -Force build | Out-Null
& $zig rc /fo build/ui.res src/ui.rc
if ($LASTEXITCODE) {exit 1}
& $zig cc @flags -mcpu=baseline -std=c++17 -Os -s -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE "-Wl,--subsystem,windows" src/main.cpp build/ui.res -luser32 -lgdi32 -lshell32 -lcomdlg32 -lcomctl32 -ld3d11 -ldxgi -ldxguid -lgdiplus -lole32 -ladvapi32 -lwinhttp -lversion -o $target
exit $LASTEXITCODE
