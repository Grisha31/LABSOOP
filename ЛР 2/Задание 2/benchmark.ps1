param([string]$Exe = (Join-Path $PSScriptRoot 'bin\LogMerge.exe'),
      [string]$Results = (Join-Path $PSScriptRoot 'measurements.csv'),
      [int]$Pairs = 12500, [int]$Repeats = 3)
$ErrorActionPreference = 'Stop'
if ($Pairs -lt 1 -or $Repeats -lt 1) { throw 'Pairs and Repeats must be positive.' }
$Exe = (Resolve-Path $Exe).Path
$Results = [IO.Path]::GetFullPath($Results)
$dir = Join-Path ([IO.Path]::GetTempPath()) ('LogMerge-bench-' + [Guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($dir)
$encoding = New-Object Text.UTF8Encoding($false)
$files = @(0..3 | ForEach-Object {Join-Path $dir "input-$_.txt"})
$reference = Join-Path $dir 'expected.txt'
$output = Join-Path $dir 'out.txt'
$writers = @()
$rows = @()
try {
    try {
        foreach ($p in (@($files) + @($reference))) {
            $w = [IO.StreamWriter]::new($p, $false, $encoding)
            $w.NewLine = "`n"
            $writers += $w
        }
        for ($t=0; $t -lt $Pairs; $t++) {
            for ($i=0; $i -lt 4; $i++) {
                foreach ($tag in @('first','second')) {
                    $line = "$t source=$i event=$tag measurement=0123456789"
                    $writers[$i].WriteLine($line)
                    $writers[4].WriteLine($line)
                }
            }
        }
    } finally { foreach ($w in $writers) { $w.Dispose() } }
    $hash = (Get-FileHash $reference).Hash
    $bytes = (Get-Item $reference).Length
    $variants = @(
        @('sync',4096,1), @('async',4096,1), @('async',4096,4),
        @('sync',65536,1), @('async',65536,1), @('async',65536,4))
    # One warm-up round, then rotate the order for the measured runs.
    for ($r=0; $r -le $Repeats; $r++) {
        for ($j=0; $j -lt $variants.Count; $j++) {
            $v = $variants[($j+$r) % $variants.Count]
            $messages = & $Exe $v[0] $v[1] $v[2] $output @files
            if ($LASTEXITCODE -ne 0) { throw "Merge failed: $messages" }
            if ((Get-FileHash $output).Hash -ne $hash) { throw 'Unexpected output SHA-256.' }
            if ($r -gt 0) {
                $m = [regex]::Match(($messages -join ' '),'elapsed_ms=([0-9.]+)')
                $p = [regex]::Match(($messages -join ' '),'peak_pending_reads=(\d+)')
                if (!$m.Success -or !$p.Success) { throw 'Missing runtime statistics.' }
                $rows += [PSCustomObject]@{run=$r;mode=$v[0];block=$v[1];limit=$v[2];
                    peak=[int]$p.Groups[1].Value;files=4;records=8*$Pairs;input_bytes=$bytes;
                    elapsed_ms=$m.Groups[1].Value;sha256=$hash}
            }
        }
    }
    $rows | Export-Csv -NoTypeInformation -Encoding UTF8 -Path $Results
    Write-Output "Measurements saved to $Results"
} finally {
    foreach ($p in (@($files) + @($reference,$output,($output+'.reads.tsv')))) { [IO.File]::Delete($p) }
    [IO.Directory]::Delete($dir)
}
