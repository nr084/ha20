param([string]$Stage,[switch]$Interop)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
. .\package.ps1
$zig=(Resolve-Path '.\.tools\zig-x86_64-windows-0.17.1\zig.exe').Path
$env:ZIG_GLOBAL_CACHE_DIR="$env:TEMP\ha20-zig"
foreach($arch in 'x86_64','x86'){
    $dir=New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
    try {
        if($Stage){ Copy-Item "$Stage\HA.wcx*" $dir } else { Expand-Archive -LiteralPath $installer -DestinationPath $dir }
        if($Interop){Copy-Item -LiteralPath '.tools\ha.exe' -Destination "$dir\reference.exe"}
        & $zig c++ -target "$arch-windows-gnu" -std=c++20 -O2 -s Test.cpp -luser32 -lgdi32 -lcomctl32 -ldwmapi -ladvapi32 -o "$dir\test.exe"
        if($LASTEXITCODE){throw "Test build failed"}
        Push-Location $dir
        try {
            if($Interop){ & .\test.exe --interop } else { & .\test.exe }
            if($LASTEXITCODE){throw "Tests failed $arch $LASTEXITCODE"}
        } finally {Pop-Location}
    } finally {
        if($dir.Parent.FullName -eq $env:TEMP){Remove-Item -LiteralPath $dir.FullName -Recurse -Force}
    }
}
