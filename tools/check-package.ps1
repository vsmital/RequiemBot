# Run only against our own freshly built archive.
param([Parameter(Mandatory)][string]$Zip, [Parameter(Mandatory)][string]$Version)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$name = "requiembot-$Version-win32"
$expected = 'requiembot-launch.exe','requiembot-dm1.dll','README.txt','requiembot.ini','LICENSE.txt','NOTICE.md','licenses/LGPL-2.1.txt'
$archive = [IO.Compression.ZipFile]::OpenRead($Zip)
try {
    $entries = foreach ($entry in $archive.Entries) {
        if (!$entry.Length) { throw 'Empty archive entry' }
        $entry.FullName.Replace('\','/')
    }
    if (Compare-Object ($expected | ForEach-Object { "$name/$_" }) $entries -CaseSensitive) {
        throw 'Unexpected ZIP manifest'
    }
} finally { $archive.Dispose() }
$dir = Join-Path (Split-Path -Parent $Zip) ('unpacked ' + [guid]::NewGuid().ToString('N'))
[IO.Compression.ZipFile]::ExtractToDirectory($Zip,$dir)
if ((Get-Content -LiteralPath "$dir/$name/README.txt" -First 1) -cne "RequiemBot $Version for Windows x86") {
    throw 'Packaged README version does not match the archive'
}
$launcher = "$dir/$name/requiembot-launch.exe"
$ini = "$dir/$name/requiembot.ini"
$original = [IO.File]::ReadAllText($ini)
function Test-LauncherConfig([string]$Config, [int]$Expected) {
    [IO.File]::WriteAllText($ini,$Config,[Text.Encoding]::ASCII)
    & $launcher --check-package
    if ($LASTEXITCODE -ne $Expected) { throw "Config test expected $Expected, got $LASTEXITCODE" }
}
Test-LauncherConfig $original 0
Test-LauncherConfig ($original.Replace('Bots=4','Bots=1')) 0
Test-LauncherConfig ($original.Replace('Bots=4','Bots=5')) 7
Test-LauncherConfig ($original.Replace('Map=DM1','Map=DM2')) 7
Test-LauncherConfig ($original.Replace('Spectator=0','Spectator=1').Replace('Map=DM1','Map=DM7')) 0
Test-LauncherConfig ($original.Replace('GameDir=dm-test','GameDir=original')) 7
Test-LauncherConfig $original 0
& $launcher --check-game
if ($LASTEXITCODE -ne 2) { throw 'Missing game should be rejected' }
# End on a successful native command for GitHub's PowerShell wrapper.
& $launcher --check-package
if ($LASTEXITCODE) { throw 'Final package check failed' }
Write-Output 'Archive and launcher checks passed'
