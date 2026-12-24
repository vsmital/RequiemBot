param([string]$Tag = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$cmake = Get-Content -LiteralPath "$root/CMakeLists.txt" -Raw
if ($cmake -notmatch 'project\(requiembot VERSION (\d+\.\d+\.\d+) ') { throw 'Missing version' }
$version = 'v' + $Matches[1]
if ($cmake -notmatch 'set\(REQUIEMBOT_SUFFIX "(-[a-z0-9.]+)?"\)') { throw 'Missing suffix' }
$version += $Matches[1]
if ($Tag -and $Tag -cne $version) { throw "Expected tag $version" }

Push-Location $root
$prior = $env:REQUIEMBOT_BUILD_DIR
try {
    $env:REQUIEMBOT_BUILD_DIR = 'build/alpha'
    & .\tools\build.cmd RelWithDebInfo
    if ($LASTEXITCODE) { throw 'Build failed' }
    ctest --test-dir build/alpha --output-on-failure --no-tests=error
    if ($LASTEXITCODE) { throw 'Tests failed' }
    $release = Join-Path $root 'out/release'
    $name = "requiembot-$version-win32"
    $work = Join-Path $root ("out/pack/" + [guid]::NewGuid().ToString('N'))
    $stage = Join-Path $work $name
    New-Item -ItemType Directory -Force -Path $release,"$stage/licenses" | Out-Null
    foreach ($file in 'requiembot-launch.exe','requiembot-dm1.dll') {
        Copy-Item -LiteralPath "build/alpha/$file" -Destination $stage
    }
    Copy-Item -LiteralPath LICENSE -Destination "$stage/LICENSE.txt"
    Copy-Item -LiteralPath NOTICE.md -Destination $stage
    Copy-Item -LiteralPath licenses/LGPL-2.1.txt -Destination "$stage/licenses"
    foreach ($file in 'README.txt','requiembot.ini') {
        $body = (Get-Content -Raw -LiteralPath "package/$file").Replace('@VERSION@',$version) -replace "\r?\n", ([Environment]::NewLine)
        [IO.File]::WriteAllText("$stage/$file",$body,[Text.Encoding]::ASCII)
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = "$work/$name.zip"
    [IO.Compression.ZipFile]::CreateFromDirectory($stage,$zip,[IO.Compression.CompressionLevel]::Optimal,$true)
    & .\tools\check-package.ps1 -Zip $zip -Version $version
    $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$zip.sha256","$hash  $name.zip" + [Environment]::NewLine,[Text.Encoding]::ASCII)
    Copy-Item -LiteralPath $zip,"$zip.sha256" -Destination $release -Force
    Write-Output "$release\$name.zip  sha256 $hash"
} finally {
    $env:REQUIEMBOT_BUILD_DIR = $prior
    Pop-Location
}
