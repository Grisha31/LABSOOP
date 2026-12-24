param(
    [string]$Exe = (Join-Path $PSScriptRoot 'bin\Release\SynthLab.exe'),
    [string]$Notes = (Join-Path $PSScriptRoot 'examples\stress.txt'),
    [int]$Rate = 44100,
    [int[]]$ThreadCounts = @(1, 2, 4, 8),
    [ValidateRange(1, 1000)][int]$Repeats = 5,
    [string]$Destination = (Join-Path $PSScriptRoot ('benchmark-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')))
)
$ErrorActionPreference = 'Stop'
$culture = [Globalization.CultureInfo]::InvariantCulture
if (!(Test-Path -LiteralPath $Exe -PathType Leaf)) { throw "Build Release x64 first: $Exe" }
if ($Rate -le 0 -or !$ThreadCounts -or ($ThreadCounts | Where-Object { $_ -le 0 } | Measure-Object).Count) {
    throw 'Use a positive sampling rate and thread counts.'
}
$null = New-Item -ItemType Directory -Path $Destination -ErrorAction Stop
$baseWav = Join-Path $Destination 'baseline.wav'
& $Exe $Notes $Rate $baseWav single 1 | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'Reference generation failed.' }
$baseHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $baseWav).Hash
$runs = [System.Collections.Generic.List[object]]::new()
$summary = [System.Collections.Generic.List[object]]::new()
foreach ($mode in 'single', 'unsafe', 'sync') {
    $counts = if ($mode -eq 'single') { @(1) } else { $ThreadCounts }
    foreach ($count in $counts) {
        $times = @()
        $matches = 0
        for ($trial = 1; $trial -le $Repeats; $trial++) {
            $wav = Join-Path $Destination 'last-run.wav'
            $lines = & $Exe $Notes $Rate $wav $mode $count
            if ($LASTEXITCODE -ne 0) { throw "Synthesis failed: $mode $count run $trial" }
            $stats = @{}
            foreach ($line in $lines) {
                $key, $value = $line -split '=', 2
                $stats[$key] = $value
            }
            $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $wav).Hash
            $same = $hash -eq $baseHash
            if ($same) { $matches++ }
            $times += [double]::Parse($stats.synthesis_ms, $culture)
            $runs.Add([pscustomobject]@{
                Mode=$mode; Requested=$count; Workers=$stats.actual_workers; Run=$trial
                Started=$stats.started; Finished=$stats.finished; TotalMs=$stats.total_ms
                SynthMs=$stats.synthesis_ms; Rate=$Rate; Notes=$stats.notes; DurationMs=$stats.duration_ms
                Samples=$stats.samples; Peak=$stats.peak_before_clip; Matches=$same; SHA256=$hash
            })
        }
        $times = @($times | Sort-Object)
        $lo = [int][Math]::Floor(($Repeats - 1) / 2)
        $hi = [int][Math]::Floor($Repeats / 2)
        $summary.Add([pscustomobject]@{
            Mode=$mode; Requested=$count; Workers=$stats.actual_workers; Runs=$Repeats
            MedianSynthMs=(($times[$lo] + $times[$hi]) / 2).ToString('F3', $culture)
            Matches=$matches
        })
    }
}
$runs | Export-Csv (Join-Path $Destination 'runs.csv') -NoTypeInformation -Encoding UTF8
$summary | Export-Csv (Join-Path $Destination 'summary.csv') -NoTypeInformation -Encoding UTF8
$summary | Format-Table -AutoSize
Write-Output "Output: $Destination"
