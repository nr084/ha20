param([string]$Stage)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$zig=(Resolve-Path '.\.tools\zig-x86_64-windows-0.17.1\zig.exe').Path
$env:ZIG_GLOBAL_CACHE_DIR="$env:TEMP\ha20-zig"
if(!$Stage){throw "Run release.ps1 or test.ps1"}
foreach($arch in 'x86_64','x86'){
    $suffix=if($arch -eq 'x86') {''} else {'64'}
    & $zig c++ -target "$arch-windows-gnu" -std=c++20 -O2 -s -shared  Plugin.cpp Codec.cpp Acoder.cpp Hsc.cpp Asc.cpp Swdict.cpp HA.rc -luser32 -lgdi32 -lcomctl32 -ldwmapi -ladvapi32 -o "$Stage\HA.wcx$suffix"
    if($LASTEXITCODE){throw "Build failed $arch"}
}
if(Test-Path -LiteralPath "$Stage\Plugin.lib"){Remove-Item -LiteralPath "$Stage\Plugin.lib"}

