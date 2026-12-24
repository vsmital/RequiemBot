param([string]$Tag = '')
$ErrorActionPreference = 'Stop'
if (!$Tag) {
    $cmake = Get-Content -LiteralPath "$PSScriptRoot/../CMakeLists.txt" -Raw
    if ($cmake -notmatch 'project\(requiembot VERSION (\d+\.\d+\.\d+) ') { throw 'Missing version' }
    $Tag = 'v' + $Matches[1]
    if ($cmake -notmatch 'set\(REQUIEMBOT_SUFFIX "(-[a-z0-9.]+)?"\)') { throw 'Missing suffix' }
    $Tag += $Matches[1]
}
# The same tag becomes a directory, ZIP filename and GitHub release identifier.
if ($Tag -cnotmatch '\Av[0-9]+\.[0-9]+\.[0-9]+(?:-[a-z0-9]+(?:\.[a-z0-9]+)*)?\z') {
    throw "Invalid package version '$Tag'. Expected v1.2.3 or v1.2.3-alpha.1"
}
$Tag
