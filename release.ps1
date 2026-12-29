$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$stage = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
try {
    & .\build.ps1 -Stage $stage.FullName
    & .\test.ps1 -Stage $stage.FullName
    New-Item -ItemType Directory -Force dist | Out-Null
    $docs = @('pluginst.inf','README.md','README.ru.md','settings-en.png','settings-ru.png','settings-en-dark.png','settings-ru-dark.png','LICENSE')
    $bin = @("$stage\HA.wcx","$stage\HA.wcx64") + $docs
    $src = @('Plugin.cpp','Theme.h','HAEngine.h','Hsc.cpp','Asc.cpp','Acoder.cpp','Swdict.cpp',
             'Codec.cpp','wcx.h','Test.cpp','HA.rc','build.ps1','test.ps1','release.ps1','index.html') + $docs
    Compress-Archive -LiteralPath $bin -DestinationPath dist\ha-2.2.zip -Force
    Compress-Archive -LiteralPath $src -DestinationPath dist\ha-2.2-src.zip -Force
    Get-FileHash dist\ha-2.2.zip,dist\ha-2.2-src.zip | ForEach-Object {
        "$($_.Hash.ToLowerInvariant())  $([IO.Path]::GetFileName($_.Path))"
    } | Set-Content dist\SHA256SUMS.txt -Encoding ascii
} finally {
    if($stage.Parent.FullName -eq $env:TEMP){Remove-Item -LiteralPath $stage.FullName -Recurse -Force}
}
