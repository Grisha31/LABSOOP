param([Parameter(Mandatory=$true)][string]$Exe)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
$dir = Join-Path ([IO.Path]::GetTempPath()) ('LogMerge-test-' + [Guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($dir)
$encoding = New-Object Text.UTF8Encoding($false)
$checks = 0
function Check($condition, [string]$message) {
    if (!$condition) { throw $message }
    $script:checks++
}
function Put([string]$name, [string]$text) {
    [IO.File]::WriteAllText((Join-Path $dir $name), $text, $encoding)
}
function RunApp([string[]]$arguments) {
    $old = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $messages = & $Exe @arguments 2>&1
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $old }
    return @{code=$code; text=($messages -join [Environment]::NewLine)}
}
function Successful([string]$mode, [int]$block, [int]$limit, [string[]]$inputs, [string]$expected) {
    $r = RunApp (@($mode,$block,$limit,'out.txt') + $inputs)
    Check ($r.code -eq 0) $r.text
    $actual = [Convert]::ToBase64String([IO.File]::ReadAllBytes((Join-Path $dir 'out.txt')))
    Check ($actual -ceq [Convert]::ToBase64String($encoding.GetBytes($expected))) 'output bytes differ'
    Check ($r.text -match 'peak_pending_reads=(\d+)') 'peak missing'
    $peak = [int]([regex]::Match($r.text,'peak_pending_reads=(\d+)').Groups[1].Value)
    Check ($peak -ge 1 -and $peak -le $limit) 'read limit exceeded'
    $offsets = @{}
    $seq = 0
    foreach ($row in (Import-Csv 'out.txt.reads.tsv' -Delimiter "`t")) {
        $seq++
        Check ([int]$row.seq -eq $seq) 'non-sequential completion sequence'
        Check ([int64]$row.offset -eq [int64]$offsets[$row.file_no]) 'offset skipped or duplicated'
        Check ([int]$row.bytes -le $block -and $row.status -in @('OK','EOF')) 'bad read completion'
        $offsets[$row.file_no] = [int64]$row.offset + [int]$row.bytes
    }
    for ($i=0; $i -lt $inputs.Count; $i++) {
        $key = [string]($i+1)
        Check ($offsets.ContainsKey($key)) 'missing read trace for source'
        Check ($offsets[$key] -eq (Get-Item -LiteralPath $inputs[$i]).Length) 'incomplete input read'
    }
}
Push-Location $dir
try {
    Put 'A' "10 a`r`n20 b`r`n20 c`r`n50 d"
    Put 'B' "5 e`n20 f`n30 g`n"
    Put 'empty' ''
    Put 'long' ("-1 " + ('X' * 2000) + "`n")
    Put 'bad' "1 ok`n12oops invalid"
    Put 'unsorted' "2 x`n1 y`n"
    foreach ($mode in @('sync','async')) {
        foreach ($size in @(1,8,4096)) {
            foreach ($limit in @(1,2,8)) {
                Successful $mode $size $limit @('A','B','empty') "5 e`n10 a`n20 b`n20 c`n20 f`n30 g`n50 d`n"
            }
        }
        Successful $mode 3 2 @('B','A') "5 e`n10 a`n20 f`n20 b`n20 c`n30 g`n50 d`n"
        Successful $mode 2 4 @('empty') ''
        Successful $mode 15 2 @('empty','long') ("-1 " + ('X' * 2000) + "`n")
        Put 'out.txt' 'KEEP'
        foreach ($file in @('bad','unsorted','missing')) {
            $r = RunApp @($mode,'4','2','out.txt','A',$file)
            Check ($r.code -ne 0 -and $r.text.Contains($file)) 'expected named input error'
            if ($file -ne 'missing') { Check ($r.text.Contains($file + ':2:')) 'line number missing' }
            Check ([IO.File]::ReadAllText((Join-Path $dir 'out.txt')) -ceq 'KEEP') 'published partial output'
        }
        $r = RunApp @($mode,'8','2','A','A')
        Check ($r.code -ne 0) 'input/output alias accepted'
    }
    foreach ($argsList in @(@('async','0','1','out.txt','A'),@('async','8','0','out.txt','A'),@('oops','8','2','out.txt','A'))) {
        $r = RunApp $argsList
        Check ($r.code -ne 0) 'bad arguments accepted'
    }
    Write-Output "Integration checks passed ($checks assertions)."
} finally {
    Pop-Location
    foreach ($name in @('A','B','empty','long','bad','unsorted','out.txt','out.txt.reads.tsv')) {
        [IO.File]::Delete((Join-Path $dir $name))
    }
    [IO.Directory]::Delete($dir)
}
