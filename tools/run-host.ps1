param([ValidateSet('DM1','DM2','DM3','DM4','DM5','DM6','DM7')][string]$Map='DM1', [switch]$DM5, [switch]$DM3, [switch]$Spectator, [switch]$GalleryTest, [switch]$LowAmmoTest, [ValidateRange(1,4)][int]$BotCount = 1, [switch]$TwoBots, [switch]$Motion, [switch]$FirefightTest, [switch]$LoopTest, [switch]$DuelTest, [switch]$CombatTest, [switch]$RampTest, [switch]$GearTest, [switch]$PickupTest, [switch]$NavTest, [switch]$LifeTest, [switch]$TestQuit, [switch]$Audit, [ValidateRange(15,900)][int]$Seconds = 300, [ValidateSet('dm1','transitions','single','client','stationary')][string]$Scenario = 'dm1')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
if ($TwoBots) {
    if ($PSBoundParameters.ContainsKey('BotCount') -and $BotCount -ne 2) { throw 'Conflicting bot counts' }
    $BotCount = 2
}
if ($TwoBots -or $PSBoundParameters.ContainsKey('BotCount')) {
    if ($Scenario -ne 'stationary' -or $Motion -or $LifeTest -or $DuelTest -or $PickupTest -or $GearTest -or $RampTest) { throw 'BotCount requires stationary firefight alone' }
    $FirefightTest = $true
}
if ($LowAmmoTest -and $BotCount -ne 4) { throw 'LowAmmoTest requires four bots' }
if ($Spectator -and ($BotCount -ne 4 -or $LowAmmoTest)) { throw 'Spectator requires four bots and normal ammo' }
if (($DM5 -and $DM3) -or (($DM5 -or $DM3) -and $PSBoundParameters.ContainsKey('Map'))) { throw 'Select one map' }
if ($DM5) { $Map='DM5' }
if ($DM3) { $Map='DM3' }
if ($Map -ne 'DM1' -and !$Spectator) { throw 'Other maps require spectator mode' }
$start = Get-Date
$run = "out/runs/$($start.ToString('yyyyMMdd-HHmmss'))-$Scenario"
New-Item -ItemType Directory -Path $run | Out-Null
$copy = 'vendor/dm-test'
$argument = '--observe'
if ($Motion) {
    if ($Scenario -ne 'single' -and !($Scenario -eq 'stationary' -and $FirefightTest)) { throw 'Motion requires single or stationary FirefightTest' }
    $argument = '--observe-motion'
}
$file = 'requiembot.log'
$botMode = 0
if ($Scenario -eq 'stationary') {
    $argument = if ($Motion) { '--dm1-motion' } else { '--dm1-stationary' }
    $botMode = 1
}
if ($Scenario -eq 'client') {
    $copy = 'vendor/dm-client'
    $argument = '--client'
    $file = 'client.log'
}
$log = Join-Path $env:LOCALAPPDATA "requiembot/$file"
if ($FirefightTest) { $LoopTest = $true }
if ($LoopTest -and $DuelTest) { throw "LoopTest excludes spawn retries" }
if ($LoopTest -or $DuelTest) { $CombatTest = $true }
if ($CombatTest) {
    if (!$botMode -or $LifeTest -or $NavTest -or $GearTest -or $PickupTest -or $RampTest) { throw 'CombatTest requires stationary alone' }
    $NavTest = $true
}
if ($RampTest) { $GearTest = $true }
if ($GearTest) { $PickupTest = $true }
if ($PickupTest) { $NavTest = $true }
if ($NavTest -and ($LifeTest -or !$botMode)) { throw 'NavTest requires stationary without LifeTest' }
if ($LifeTest -or $NavTest) { $Audit = $true }
# Use a single free-for-all map even when the named preset selects teams or rotation.
$preset = $null
try {
if ($Map -in 'DM2','DM4','DM6','DM7') {
    $target = Join-Path $PWD "$copy/Gamers/$Map.mpc"
    $template = Get-Content -LiteralPath "$copy/Gamers/DM1.mpc" -Raw
    if ($template -notmatch '^0\r?\n1\r?\nDM1\r?\n') { throw 'Expected single-map DM1 template' }
    $backup = Join-Path $PWD "$run/original.mpc"
    Copy-Item -LiteralPath $target -Destination $backup
    $preset = $target
    [IO.File]::WriteAllText($preset,$template.Replace('DM1',$Map.ToUpperInvariant()),[Text.Encoding]::ASCII)
}
$priorMap = $env:REQUIEMBOT_TEST_MAP
if ($GalleryTest -and (!$Spectator -or $Map -ne 'DM4')) { throw 'GalleryTest requires DM4 spectator mode' }
$priorGallery = $env:REQUIEMBOT_TEST_GALLERY
$priorSpectator = $env:REQUIEMBOT_SPECTATE
$priorLow = $env:REQUIEMBOT_TEST_LOW_AMMO
$priorCount = $env:REQUIEMBOT_COUNT
$priorFight = $env:REQUIEMBOT_TEST_FIGHT
$priorLoop = $env:REQUIEMBOT_TEST_LOOP
$priorDuel = $env:REQUIEMBOT_TEST_DUEL
$priorCombat = $env:REQUIEMBOT_TEST_COMBAT
$priorRamp = $env:REQUIEMBOT_TEST_RAMP
$priorGear = $env:REQUIEMBOT_TEST_GEAR
$priorPickup = $env:REQUIEMBOT_TEST_PICKUP
$priorNav = $env:REQUIEMBOT_TEST_NAV
$priorLife = $env:REQUIEMBOT_TEST_LIFE
$priorAudit = $env:REQUIEMBOT_TEST_AUDIT
$priorQuit = $env:REQUIEMBOT_TEST_QUIT
try {
    $env:REQUIEMBOT_TEST_MAP = $Map.ToUpperInvariant()
    $env:REQUIEMBOT_TEST_GALLERY = if ($GalleryTest) { '1' } else { $null }
    $env:REQUIEMBOT_SPECTATE = if ($Spectator) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_LOW_AMMO = if ($LowAmmoTest) { "1" } else { $null }
    $env:REQUIEMBOT_COUNT = if ($FirefightTest) { "$BotCount" } else { $null }
    $env:REQUIEMBOT_TEST_FIGHT = if ($FirefightTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_LOOP = if ($LoopTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_DUEL = if ($DuelTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_COMBAT = if ($CombatTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_RAMP = if ($RampTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_GEAR = if ($GearTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_PICKUP = if ($PickupTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_NAV = if ($NavTest) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_LIFE = if ($LifeTest -and $botMode) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_AUDIT = if ($Audit -and $botMode) { "1" } else { $null }
    $env:REQUIEMBOT_TEST_QUIT = if (($TestQuit -or $Audit) -and $botMode) { '1' } else { $null }
    $observer = Start-Process -FilePath 'build/requiembot-launch.exe' -ArgumentList $argument -WindowStyle Hidden -PassThru -RedirectStandardOutput "$run/pid.txt" -RedirectStandardError "$run/error.txt"
} finally {
    $env:REQUIEMBOT_TEST_MAP = $priorMap
    $env:REQUIEMBOT_TEST_GALLERY = $priorGallery
    $env:REQUIEMBOT_SPECTATE = $priorSpectator
    $env:REQUIEMBOT_TEST_LOW_AMMO = $priorLow
    $env:REQUIEMBOT_COUNT = $priorCount
    $env:REQUIEMBOT_TEST_FIGHT = $priorFight
    $env:REQUIEMBOT_TEST_LOOP = $priorLoop
    $env:REQUIEMBOT_TEST_DUEL = $priorDuel
    $env:REQUIEMBOT_TEST_COMBAT = $priorCombat
    $env:REQUIEMBOT_TEST_RAMP = $priorRamp
    $env:REQUIEMBOT_TEST_GEAR = $priorGear
    $env:REQUIEMBOT_TEST_PICKUP = $priorPickup
    $env:REQUIEMBOT_TEST_NAV = $priorNav
    $env:REQUIEMBOT_TEST_LIFE = $priorLife
    $env:REQUIEMBOT_TEST_QUIT = $priorQuit
    $env:REQUIEMBOT_TEST_AUDIT = $priorAudit
}
try {
    while (!$observer.HasExited -and (Get-Date) -lt $start.AddSeconds($Seconds)) {
        if (Test-Path "$run/stop") { break }
        Start-Sleep -Milliseconds 500
    }
} finally {
    $gameId = Get-Content "$run/pid.txt" -First 1
    if ($gameId -and !$observer.HasExited) {
        $game = Get-Process -Id $gameId -ErrorAction SilentlyContinue
        if ($game -and $game.Path -eq (Resolve-Path "$copy/D3D.exe").Path -and $game.StartTime -ge $start) {
            Stop-Process -Id $game.Id
        }
    }
    if (!$observer.WaitForExit(5000)) { throw 'Observer still running' }
    if ($gameId -and (Test-Path $log)) {
        $lines = Get-Content $log
        $begin = [array]::LastIndexOf([object[]]$lines, "D3D observer pid=$gameId bots=$botMode")
        if ($begin -ge 0) { $lines[$begin..($lines.Length-1)] | Set-Content "$run/requiembot.log" }
    }
    $botLog = Join-Path $env:LOCALAPPDATA 'requiembot/dm1-bot.log'
    if ($botMode -and (Test-Path $botLog) -and (Get-Item $botLog).LastWriteTime -ge $start) {
        Copy-Item -LiteralPath $botLog -Destination $run
    }
    $motionLog = Join-Path $env:LOCALAPPDATA 'requiembot/motion.csv'
    if ($Motion -and $gameId -and (Test-Path $motionLog) -and (Get-Item $motionLog).LastWriteTime -ge $start) {
        Copy-Item -LiteralPath $motionLog -Destination $run
    }
    $frameLog = Join-Path $env:LOCALAPPDATA 'requiembot/dm1-frame.log'
    if ($Scenario -ne 'client' -and $gameId -and (Test-Path $frameLog) -and (Get-Item $frameLog).LastWriteTime -ge $start) {
        Copy-Item -LiteralPath $frameLog -Destination $run
    }
    Get-ChildItem "$env:LOCALAPPDATA/CrashDumps",$copy -Filter 'D3D*.dmp' -ErrorAction SilentlyContinue |
        Where-Object LastWriteTime -ge $start | Copy-Item -Destination $run
    Write-Output $run
}
if ($observer.ExitCode) { throw "Launch failed, see $run/error.txt" }
} finally {
    if ($preset) { Copy-Item -LiteralPath $backup -Destination $preset }
}
