$manifest = Get-Content -Raw -LiteralPath "$PSScriptRoot\pluginst.inf"
if ($manifest -notmatch '(?m)^version=(\d+\.\d+)\r?$') { throw 'Invalid plugin version' }
$version = $Matches[1]
$installer = "$PSScriptRoot\dist\wcx_HA_$version.zip"
$sources = "$PSScriptRoot\dist\wcx_HA_$version-src.zip"
