param([string]$Server = "$PSScriptRoot\build\Release\checker.exe")
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Net.Http
$Server = (Resolve-Path -LiteralPath $Server).Path
$folder = [IO.Path]::GetTempPath()
$dataName = 'lab3-' + [guid]::NewGuid().ToString('N') + '.json'
$handler = [Net.Http.HttpClientHandler]::new()
$handler.UseProxy = $false
$http = [Net.Http.HttpClient]::new($handler)
$http.Timeout = [TimeSpan]::FromSeconds(5)
$script:process = $null

function Start-LabServer {
    $info = [Diagnostics.ProcessStartInfo]::new($Server, "0 $dataName")
    $info.WorkingDirectory = $folder
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $script:process = [Diagnostics.Process]::Start($info)
    $line = $script:process.StandardOutput.ReadLineAsync()
    if (!$line.Wait(10000) -or $line.Result -notmatch '^http://127\.0\.0\.1:\d+$') {
        throw 'Server startup failed'
    }
    $script:url = $line.Result
    Write-Host "Server $script:url"
}

function Stop-LabServer {
    if ($script:process) {
        if (!$script:process.HasExited) { $script:process.Kill() }
        $script:process.WaitForExit()
        $script:process.Dispose()
        $script:process = $null
    }
}

function Send-LabRequest([string]$method, [string]$path, [int]$status, [string]$body = '') {
    $request = [Net.Http.HttpRequestMessage]::new([Net.Http.HttpMethod]::new($method), "$script:url$path")
    if ($body) {
        $request.Content = [Net.Http.StringContent]::new($body, [Text.Encoding]::UTF8, 'application/json')
    }
    $response = $null
    try {
        $response = $http.SendAsync($request).GetAwaiter().GetResult()
        $json = $response.Content.ReadAsStringAsync().GetAwaiter().GetResult()
        $code = [int]$response.StatusCode
        Write-Host "$method $path $body"
        Write-Host "  $code $json"
        if ($code -ne $status) { throw "Expected $status, received $code" }
        if ($json) { return ($json | ConvertFrom-Json) }
    } finally {
        if ($null -ne $response) { $response.Dispose() }
        $request.Dispose()
    }
}

function Test-LabCondition([bool]$ok, [string]$message) {
    if (!$ok) { throw $message }
}

try {
    Start-LabServer
    $null = Send-LabRequest POST /students 201 '{"name":"Anna"}'
    $null = Send-LabRequest PUT /students/1 200 '{"name":"Anna Ivanova"}'
    $null = Send-LabRequest POST /tasks 201 '{"title":"Capital of France","expected":"Lyon","kind":"exact"}'
    $null = Send-LabRequest PUT /tasks/1 200 '{"title":"Capital of France","expected":"Paris","kind":"exact"}'
    $null = Send-LabRequest POST /submissions 404 '{"student_id":9,"task_id":1,"answer":"Paris"}'
    $a = Send-LabRequest POST /submissions 201 '{"student_id":1,"task_id":1,"answer":"paris"}'
    $b = Send-LabRequest POST /submissions 201 '{"student_id":1,"task_id":1,"answer":"Paris"}'
    Test-LabCondition (!$a.result.correct -and $b.result.correct -and $a.id -ne $b.id) 'Exact comparison'
    $null = Send-LabRequest DELETE /students/1 409
    $null = Send-LabRequest DELETE /tasks/1 409
    $null = Send-LabRequest PUT /tasks/1 409 '{"title":"Capital","expected":"Lyon","kind":"exact"}'
    $null = Send-LabRequest DELETE /submissions/1 405
    $null = Send-LabRequest PUT /results/1 405 '{}'
    $before = Send-LabRequest GET /tasks/1/stats 200
    Test-LabCondition ($before.total -eq 2 -and $before.correct -eq 1) 'Statistics'
    $null = Send-LabRequest POST /students 201 '{"name":"Temporary"}'
    $null = Send-LabRequest DELETE /students/2 204
    $null = Send-LabRequest GET /students/2 404
    $null = Send-LabRequest POST /students 400 '{'
    $null = Send-LabRequest GET '/submissions?student_id=1' 200
    Stop-LabServer
    Write-Host '--- Restart with the same JSON file ---'
    Start-LabServer
    $after = Send-LabRequest GET /tasks/1/stats 200
    Test-LabCondition ($after.total -eq $before.total -and $after.correct -eq $before.correct) 'Restart'
    $answers = @(Send-LabRequest GET '/results?task_id=1' 200)
    Test-LabCondition ($answers.Count -eq 2 -and $answers[1].correct) 'Saved results'
    $student = Send-LabRequest POST /students 201 '{"name":"Alex"}'
    Test-LabCondition ($student.id -eq 3) 'Persistent counter'
    Write-Host 'PASS: HTTP API and persistence'
} finally {
    Stop-LabServer
    $http.Dispose()
    [IO.File]::Delete([IO.Path]::Combine($folder, $dataName))
}
