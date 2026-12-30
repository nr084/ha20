$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
. .\package.ps1
foreach ($page in 'README.md','README.ru.md','index.html','ru.html') {
    if (!(Get-Content -Raw $page).Contains([IO.Path]::GetFileName($installer))) {
        throw "Update the download link in $page for $version"
    }
}
$stage = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
try {
    & .\build.ps1 -Stage $stage.FullName
    & .\test.ps1 -Stage $stage.FullName
    New-Item -ItemType Directory -Force dist | Out-Null
    $docs = @('pluginst.inf','README.md','README.ru.md','LICENSE')
    $bin = @("$stage\HA.wcx","$stage\HA.wcx64") + $docs
    $src = @('Plugin.cpp','Theme.h','HAEngine.h','Hsc.cpp','Asc.cpp','Acoder.cpp','Swdict.cpp',
             'Codec.cpp','wcx.h','Test.cpp','HA.rc','build.ps1','test.ps1','release.ps1','package.ps1',
             'index.html','ru.html','style.css','stack.svg','mark.svg') + $docs
    Compress-Archive -LiteralPath $bin -DestinationPath $installer -Force
    Compress-Archive -LiteralPath $src -DestinationPath $sources -Force
    Get-FileHash $installer,$sources | ForEach-Object {
        "$($_.Hash.ToLowerInvariant())  $([IO.Path]::GetFileName($_.Path))"
    } | Set-Content dist\SHA256SUMS.txt -Encoding ascii
} finally {
    if($stage.Parent.FullName -eq $env:TEMP){Remove-Item -LiteralPath $stage.FullName -Recurse -Force}
}
