<#
.SYNOPSIS
    Screenshots of ChessGui views, without clicking through the app.

.DESCRIPTION
    Runs ChessGui.exe in screenshot mode (--screenshot, see main.cpp) once per scene. Each run uses
    a fresh temporary profile (no users, settings or saves of yours are read or changed), opens the
    scene, saves <OutDir>\<scene>[-black][-dark][-<look>][-Name][-<size>].png and exits. The app window is transparent,
    has no taskbar button and ignores the mouse, so nothing appears on screen. Screenshots are at 100%
    scale (one pixel per QML pixel), whatever the monitor's scaling.

    Sanity gate: Qt's DLLs must be next to the exe or on PATH (checked first). If the first scene
    fails, or the app doesn't run at all (a missing DLL, a crash), the remaining scenes are skipped.

.EXAMPLE
    .\scripts\Take-Screenshot.ps1
    Home -> test-results\screens\home.png

.EXAMPLE
    .\scripts\Take-Screenshot.ps1 -Scene game -Moves "f2f3 e7e5 g2g4 d8h4" -Name foolsmate
    Two-player game after Fool's mate, with the result card.

.EXAMPLE
    .\scripts\Take-Screenshot.ps1 -Scene 'game@1920x1080', 'drag@1400x900@black'
    Scenes at their own window size (BL-13's player column): game-1920x1080.png, drag-black-1400x900.png.

.EXAMPLE
    .\scripts\Take-Screenshot.ps1 -Scene all -Dark -Build
    Build Release first, then every scene in dark mode.
#>
[CmdletBinding()]
param(
    # welcome, welcome-servers, create-user, profiles, home, continue, continue-online, game, leave-online, review, result, ended, moves, select, drag, drag-off, settings, about, shortcuts, restore, levels,
    # profile, profile-local, profile-expired, import, online, online-empty, online-disconnected, computer, players, captures, games, games-empty, games-filter,
    # chess960, chess960-select, chess960-castled, computer-960 (LI-01A), computer-characters, computer-maia, character (BL-54), home-robots, robots-setup, robots-game, games-robots (BL-52), engines-networks, engines-download, engines-download-ask, engines-downloading (BL-53), capture, capture-ep, premove-capture (BL-21), online-game-menu (LI-10), online-recent (LI-15), broadcast (BL-22),
    # quick-pairing, quick-pairing-waiting, quick-pairing-nearby (LI-40), quick-pairing-indicator, seek-dialog, seek-dialog-blitz, seek-dialog-days (LI-09),
    # pieces, game-chessnut, game-obsidian (BL-43), or all
    # A scene can name its own window size and side: scene@WxH[@black], e.g. game@1920x1080 (all runs
    # the list in $sizedScenes after the others).
    # (not in all: robot, premove-robot, slides, takeback, timing, play)
    # (login, menu and board: the older names of profiles, home and game)
    [string[]]$Scene = @('home'),
    # game scene: UCI moves to play first, e.g. "e2e4 e7e5"
    [string]$Moves,
    # game scene: play Black (board turned around)
    [switch]$Black,
    [switch]$Dark,
    # The look (Settings -> Look, BL-67); another than classic goes into the file name: home-dark-icy.png
    [ValidateSet('classic', 'icy', 'christmas')]
    [string]$Look = 'classic',
    # The app's high-contrast colours (Theme.highContrast). The Fluent controls keep the normal
    # look: they only follow Windows' own contrast theme.
    [switch]$HighContrast,
    # Window size WxH, e.g. 1400x900 (landscape shows the move list beside the board). Default 768x1054.
    [string]$Size,
    # Extra wait in ms before the screenshot (default 1000)
    [int]$Delay = 1000,
    # Suffix for the file name, e.g. -Name foolsmate -> game-foolsmate.png
    [string]$Name,
    [string]$OutDir = (Join-Path $PSScriptRoot '..\test-results\screens'),
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',
    # Build ChessGui first (MSBuild found with vswhere)
    [switch]$Build,
    # -platform offscreen: works on a locked screen (where a real window renders no frames and
    # animations freeze), but is always dark: the Fluent style can't switch its palette there.
    [switch]$Offscreen,
    # Keep each scene's app log (<picture>.png.log) also when it succeeds: the [Timing] and [Frame trace]
    # lines (BL-11).
    [switch]$KeepLog,
    # robot, premove-robot and play: the real engine (./engines/ or PATH) instead of FakeUci, the UI
    # tests' stand-in (BL-05), which plays the same moves every time
    [switch]$Stockfish
)

$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$allScenes = 'welcome', 'welcome-servers', 'create-user', 'profiles', 'home', 'continue', 'continue-online', 'continue-list', 'continue-list-online',
             'continue-list-robot', 'game', 'leave-online', 'review', 'result', 'ended', 'moves', 'select', 'drag', 'drag-off',
             'settings', 'about', 'shortcuts', 'restore', 'engines', 'engines-failed', 'engines-find', 'engines-networks', 'engines-download', 'engines-download-ask', 'engines-downloading', 'levels', 'profile', 'profile-local', 'profile-expired', 'import', 'online', 'online-empty', 'online-disconnected', 'computer', 'players',
             'clock', 'clock-low', 'clock-flag', 'clock-flag-draw', 'clock-promotion', 'clock-continue', 'stalemate', 'players-many', 'clock-online', 'clock-correspondence', 'online-blitz', 'online-challenge', 'online-960', 'online-days',
             'premove', 'premove-played', 'premove-dropped', 'reconnecting', 'challenge', 'challenge-unplayable', 'challenge-ingame', 'online-challenges', 'online-challenges-decline',
             'captures', 'check', 'draw-offer', 'home-message', 'messages', 'opponent-left', 'opponent-left-claim', 'opponent-left-turn',
             'opponent-left-error', 'lichess-result', 'lichess-new-opponent', 'first-move', 'first-move-aborted', 'chat-badge', 'chat-open', 'chat-open-ended', 'rejoin', 'continue-starting', 'continue-list-starting', 'challenge-accepting', 'starting', 'more-menu',
             'games', 'games-empty', 'games-filter', 'games-lichess', 'play-from-here', 'play-from-here-menu', 'replay', 'analysis', 'robot', 'premove-robot',
             'chess960', 'chess960-select', 'chess960-castled', 'computer-960', 'computer-characters', 'computer-maia', 'character', 'capture', 'capture-ep', 'premove-capture', 'online-game-menu', 'online-recent', 'broadcast',
             'home-robots', 'robots-setup', 'robots-game', 'games-robots',
             'quick-pairing', 'quick-pairing-waiting', 'quick-pairing-nearby', 'quick-pairing-indicator', 'seek-dialog', 'seek-dialog-blitz', 'seek-dialog-days',
             'pieces', 'game-chessnut', 'game-obsidian'
# The scenes with the robot play against FakeUci (BL-05 step 3), the game it follows: robot (White)
# mates with Qh5#; premove-robot: 1... e5 after e4, then Nc6 after the premoved Nf3; play: its first
# legal moves. -Stockfish: the real engine instead (their pictures then vary).
$engineScenes = @{ 'robot' = 'e2e4 f7f6 d2d4 g7g5 d1h5'; 'premove-robot' = 'e2e4 e7e5 g1f3 b8c6'; 'play' = '' }
# BL-13: the game page in wide windows (the player column left of the board), and sizes that must
# keep the cards above and below the board.
$sizedScenes = 'online-days@640x900', 'game@1920x1080', 'game@1400x900', 'clock-online@1920x1080', 'captures@1400x900', 'review@1400x900',
               'ended@1400x900', 'result@1400x900', 'challenge-ingame@1400x900', 'drag@1400x900@black',
               'reconnecting@1400x900', 'check@1400x900', 'check@960x1040', 'draw-offer@1400x900', 'draw-offer@640x560', 'messages@1400x900', 'opponent-left@1400x900', 'opponent-left-claim@1400x900', 'lichess-result@1400x900', 'lichess-new-opponent@640x560', 'first-move@1400x900', 'opponent-left-claim@640x560', 'opponent-left-turn@640x560', 'messages@640x560', 'continue-list@1400x900', 'continue-list@640x560', 'game@1100x900', 'game@960x1040', 'game@1000x560',
               'games@640x560', 'games-lichess@640x560','games@1400x900', 'review@640x560', 'replay@640x560', 'play-from-here-menu@640x560', 'computer@640x560', 'computer-960@640x560', 'computer-characters@640x560', 'levels@640x560', 'engines-networks@640x560', 'engines-download@640x560', 'settings@640x560', 'welcome-servers@640x560', 'about@640x560', 'shortcuts@640x560', 'character@1400x900', 'analysis@1400x900', 'analysis@640x560', 'pieces@640x560', 'chat-badge@640x560', 'chat-open@640x560', 'chat-open-ended@640x560',
               'chess960@1400x900', 'chess960-castled@640x560', 'quick-pairing@640x560', 'quick-pairing-waiting@640x560', 'quick-pairing-indicator@640x560', 'seek-dialog@640x560',
               'home-robots@640x560', 'robots-setup@640x560', 'robots-game@1400x900', 'robots-game@640x560', 'games-robots@640x560'
if ($Scene -contains 'all') { $Scene = $allScenes + $sizedScenes }
foreach ($s in $Scene) {
    $s = ($s -split '@')[0]
    if ($s -notin ($allScenes + 'login', 'menu', 'board', 'slides', 'takeback', 'timing', 'play')) { throw "Unknown scene '$s'. Scenes: $($allScenes -join ', '), all" }
}

if ($Build) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    if (-not $msbuild) { throw 'MSBuild not found' }
    & $msbuild "$root\ChessCore.sln" '/t:ChessGui;FakeUci' "/p:Configuration=$Configuration" /p:Platform=x64 /m /v:minimal /nologo
    if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }
}

$exe = "$root\x64\$Configuration\ChessGui.exe"
if (-not (Test-Path $exe)) { throw "$exe not found - build it first (-Build)" }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$OutDir = Resolve-Path $OutDir

# Without Qt's DLLs Windows shows a "DLL not found" dialog for every run: check once, before the first.
$qtCore = if ($Configuration -eq 'Debug') { 'Qt6Cored.dll' } else { 'Qt6Core.dll' }
$dllDirs = @(Split-Path $exe) + ($env:PATH -split ';' | Where-Object { $_ })
if (-not ($dllDirs | Where-Object { Test-Path (Join-Path $_ $qtCore) } | Select-Object -First 1)) {
    throw "$qtCore not found next to the exe or on PATH. Add Qt's bin first, e.g. " +
          "`$env:PATH = 'D:\Tools\Qt\6.12.0\msvc2022_64\bin;' + `$env:PATH"
}

$exitMeaning = @{ 1 = 'grabbing or saving the window failed'; 2 = 'timed out waiting for the scene';
                  3 = 'QML failed to load'; 4 = 'unknown scene'; 5 = 'no Lichess plugin (online\LichessOnline.dll)' }
# The robot scenes set the engine of the app they start in this shell's environment: the shell's
# own values (none, or an engine of its own) are put back for the other scenes and at the end.
$engineVars = 'CHESS_ENGINE_PATH', 'FAKEUCI_MOVES', 'FAKEUCI_DELAY_MS'
$savedEnv = @{}
foreach ($v in $engineVars) { $savedEnv[$v] = [Environment]::GetEnvironmentVariable($v, 'Process') }
# One that wasn't set is removed: PowerShell passes $null to SetEnvironmentVariable as "", which would leave
# it set but empty (BL-37: the UI tests then took an empty CHESS_ENGINE_PATH as named and played Stockfish).
function Restore-EngineEnv {
    foreach ($v in $engineVars) {
        if ($savedEnv[$v]) { [Environment]::SetEnvironmentVariable($v, $savedEnv[$v], 'Process') }
        else { Remove-Item "Env:$v" -ErrorAction SilentlyContinue }
    }
}
$fake = "$root\x64\$Configuration\FakeUci.exe"
$skippedScenes = @()
$failed = 0
$done = 0
try {
    foreach ($run in $Scene) {
        $parts = @($run -split '@')   # scene[@WxH[@black]]
        $s = $parts[0]
        $runSize = if ($parts.Count -gt 1) { $parts[1] } else { $Size }
        $runBlack = $Black -or ($parts -contains 'black')
        # Built step by step: Windows PowerShell 5.1 dropped the size from a (... | Where-Object) list.
        $nameParts = @($s)
        if ($runBlack) { $nameParts += 'black' }
        if ($Dark -or $Offscreen) { $nameParts += 'dark' }
        if ($Look -ne 'classic') { $nameParts += $Look }
        if ($HighContrast) { $nameParts += 'hc' }
        if ($Name) { $nameParts += $Name }
        if ($parts.Count -gt 1) { $nameParts += $parts[1] }
        $baseName = $nameParts -join '-'
        $file = Join-Path $OutDir "$baseName.png"
        Remove-Item $file -ErrorAction SilentlyContinue   # a failed scene leaves no old picture behind (Compare-Screenshots.ps1)
        # "rejoin" (BL-18) is the game page's first frame: no delay, unless one was asked for.
        $sceneDelay = if ($s -eq 'rejoin' -and -not $PSBoundParameters.ContainsKey('Delay')) { 0 } else { $Delay }
        $argList = @('--screenshot', "`"$file`"", '--scene', $s, '--delay', $sceneDelay)
        if ($Offscreen) { $argList = @('-platform', 'offscreen') + $argList }
        if ($Moves) { $argList += '--moves', "`"$Moves`"" }
        if ($runBlack) { $argList += '--black' }
        if ($Dark)  { $argList += '--dark' }
        if ($Look -ne 'classic') { $argList += '--look', $Look }
        if ($HighContrast) { $argList += '--high-contrast' }
        if ($runSize) { $argList += '--size', $runSize }

        # The robot's engine: FakeUci and its game for the robot scenes (not built: the scene is skipped,
        # the others still taken), else whatever the app finds, the shell's CHESS_ENGINE_PATH included.
        if ($engineScenes.ContainsKey($s) -and -not $Stockfish) {
            if (-not (Test-Path $fake)) {
                Write-Host "SKIP  $s - $fake not built (-Build), or use -Stockfish" -ForegroundColor Yellow
                $skippedScenes += $run
                continue
            }
            $env:CHESS_ENGINE_PATH = $fake
            $env:FAKEUCI_MOVES = $engineScenes[$s]
            $env:FAKEUCI_DELAY_MS = '0'
        } else {
            Restore-EngineEnv
        }
        $p = Start-Process $exe -ArgumentList $argList -Wait -PassThru
        if ($p.ExitCode -eq 0) {
            if (-not $KeepLog) { Remove-Item "$file.log" -ErrorAction SilentlyContinue }
            Write-Host "OK    $file"
        } else {
            $failed++
            Write-Host "FAIL  $s - exit code $($p.ExitCode): $($exitMeaning[$p.ExitCode])" -ForegroundColor Red
            if (Test-Path "$file.log") { Write-Host "Log: $file.log"; Get-Content "$file.log" | Select-Object -Last 20 }
        }
        $done++

        # Sanity gate: if the first scene fails, or the app didn't run at all (not one of its own exit
        # codes: a missing DLL, a crash), the other scenes would only fail the same way. Stop here.
        $appFailed = $p.ExitCode -ne 0 -and -not $exitMeaning.ContainsKey($p.ExitCode)
        if ($done -lt $Scene.Count -and $p.ExitCode -ne 0 -and ($done -eq 1 -or $appFailed)) {
            $skipped = $Scene.Count - $done
            Write-Host "STOP  $skipped more scene(s) not run: fix the failure above first" -ForegroundColor Red
            $failed += $skipped
            break
        }
    }
} finally {
    Restore-EngineEnv
}
if ($skippedScenes.Count -gt 0) {
    Write-Host "$($skippedScenes.Count) scene(s) skipped, FakeUci not built: $($skippedScenes -join ', ')" -ForegroundColor Yellow
}
exit $failed
