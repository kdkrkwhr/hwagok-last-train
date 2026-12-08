param(
    [ValidateSet('Portal','Combo','Impact','Station','Framework','Workshop','Chapter','ChapterReverse')]
    [string[]]$Suites=@('Portal','Combo','Impact','Station','Framework','Workshop'),
    [string]$RunLabel='Phase2',
    [string]$GameExecutable
)
$ErrorActionPreference='Stop'
$projectDir=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$editor=Join-Path $env:USERPROFILE 'Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
if (-not (Test-Path -LiteralPath $editor)) { $editor=Join-Path $env:ProgramFiles 'Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe' }
$project=Join-Path $projectDir 'BeforeTheRainScene.uproject'
$runner=$editor
$bootArgs=@('"{0}"' -f $project)
if ($GameExecutable) {
    $runner=(Resolve-Path -LiteralPath $GameExecutable).Path
    $bootArgs=@()
}
$failed=0
foreach ($suite in $Suites) {
    $log=Join-Path $projectDir ("Saved/Logs/{0}{1}.log" -f $RunLabel,$suite)
    $marker="RAIN_${suite}_QA".ToUpperInvariant()+' result=(PASS|FAIL)'
    $environmentSuite=$suite -in @('Portal','Workshop','Chapter','ChapterReverse')
    $timeLimit=if ($environmentSuite) {15} else {6}
    $simulationLimit=if ($environmentSuite) {480} else {120}
    $arguments=$bootArgs + @('/Game/RainBookshopDialogue','-game','-windowed','-ResX=1280','-ResY=720','-unattended','-NoSplash','-benchmark','-fps=30',("-seconds={0}" -f $simulationLimit),("-Rain{0}QA" -f $suite),('"-abslog={0}"' -f $log))
    $started=Get-Date
    $process=Start-Process -FilePath $runner -ArgumentList $arguments -PassThru -WindowStyle Hidden
    $verdict=$null
    try {
        do {
            Start-Sleep -Seconds 2
            if ((Test-Path -LiteralPath $log) -and (Get-Item -LiteralPath $log).LastWriteTime -ge $started) {
                $match=Select-String -LiteralPath $log -Encoding UTF8 -Pattern $marker | Select-Object -Last 1
                if ($match) { $verdict=$match.Line; break }
            }
            $process.Refresh()
        } while (-not $process.HasExited -and ((Get-Date)-$started).TotalMinutes -lt $timeLimit)
    } finally {
        if (-not $process.HasExited) {
            $null=$process.CloseMainWindow()
            if (-not $process.WaitForExit(12000)) { $process.Kill(); $process.WaitForExit() }
        }
    }
    $fatal=$null
    if ((Test-Path -LiteralPath $log) -and (Get-Item -LiteralPath $log).LastWriteTime -ge $started) {
        $fatal=Select-String -LiteralPath $log -Encoding UTF8 -Pattern 'Fatal error:|appError called:|GPU Crashed or D3D Device Removed|Unhandled Exception:' | Select-Object -First 1
    }
    if ($fatal) { Write-Output ("FAILED {0}: {1} {2}" -f $suite,$fatal.Line,$log); $failed++ }
    elseif ($verdict -and $verdict -match 'result=PASS') { Write-Output $verdict }
    else { Write-Output ("FAILED {0}: {1} {2}" -f $suite,$verdict,$log); $failed++ }
}
if ($failed) { exit 1 }
