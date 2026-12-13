[CmdletBinding()]
param(
    [switch]$Quick,
    [switch]$Package,
    [switch]$Dev,
    [switch]$ShowWindows,
    [switch]$FreshReference,
    [switch]$Exhaustive,
    [ValidateRange(1, [int]::MaxValue)]
    [int]$Jobs,
    [ValidateSet('optimized', 'optimized-clang')]
    [string[]]$Preset,
    [string]$ReferenceDirectory = $env:WAFFLE_NATIVE_REFERENCE_DIR
)

$ErrorActionPreference = 'Stop'
$native = Split-Path -Parent $PSScriptRoot
$repository = Split-Path -Parent $native
if (!$PSBoundParameters.ContainsKey('Jobs')) {
    $Jobs = if ($ShowWindows) { 1 } else { 4 }
}
if (!$Preset) {
    $Preset = if ($Quick) { @('optimized') } else { @('optimized', 'optimized-clang') }
}
$Preset = @($Preset | ForEach-Object { $_.ToLowerInvariant() } | Select-Object -Unique)
if ($Quick -and $Preset.Count -ne 1) {
    Write-Host 'FAIL options - Quick requires one optimized preset.'
    exit 2
}

$started = [DateTime]::UtcNow
$timer = [Diagnostics.Stopwatch]::StartNew()
$results = [Collections.Generic.List[object]]::new()
$runName = '{0:yyyyMMddTHHmmssfffZ}-{1}' -f $started, [guid]::NewGuid().ToString('N').Substring(0, 8)
$artifactRoot = $repository
foreach ($part in 'artifacts', 'verify-native', $runName) {
    $artifactRoot = Join-Path $artifactRoot $part
    if (!(Test-Path -LiteralPath $artifactRoot)) {
        New-Item -ItemType Directory -Path $artifactRoot | Out-Null
    }
    $directory = Get-Item -LiteralPath $artifactRoot
    if (!$directory.PSIsContainer -or ($directory.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Verification output must be a local directory: $artifactRoot"
    }
}

function New-RunDirectory([string]$RelativePath) {
    $path = Join-Path $artifactRoot $RelativePath
    return (New-Item -ItemType Directory -Path $path).FullName
}

$logs = New-RunDirectory 'logs'
$scratch = New-RunDirectory 'tmp'
$null = New-RunDirectory 'captures'
$fixtures = New-RunDirectory 'fixtures'
$reference = Join-Path $artifactRoot 'reference'
$environment = [Environment]::GetEnvironmentVariables('Process')
. "$PSScriptRoot/reference-cache.ps1"

function Add-Result($Result) {
    $results.Add($Result)
    Write-Host ('{0,-4} {1}/{2} ({3:F2}s) - {4}' -f $Result.status.ToUpperInvariant(),
        $Result.stage, $Result.check, $Result.seconds, $Result.message)
}

function Format-Argument([string]$Value) {
    # Windows passes a single command line to the child, including on PowerShell 5.
    if ($Value -eq '' -or $Value -match '[\s"]') {
        return '"' + ($Value -replace '(\\*)"', '$1$1\"' -replace '(\\+)$', '$1$1') + '"'
    }
    return $Value
}

function Start-Check {
    param(
        [string]$Stage,
        [string]$Check,
        [string]$Command,
        [string[]]$Arguments,
        [string]$Directory = $repository,
        [int]$TimeoutSeconds = 180,
        [int]$ExpectedExit = 0,
        [string]$ExpectedMessage,
        [string]$Success,
        [string]$Blocked,
        [switch]$Isolated
    )
    $result = [ordered]@{
        stage = $Stage; check = $Check; status = 'skip'; seconds = 0;
        command = @($Command) + $Arguments; directory = $Directory;
        expectedExit = $ExpectedExit; exitCode = $null; message = $Blocked
    }
    $run = @{
        result = $result; stem = "$Stage-$Check"; timeout = $TimeoutSeconds;
        expectedMessage = $ExpectedMessage; success = $Success
    }
    if ($Blocked) { return $run }
    $run.clock = [Diagnostics.Stopwatch]::StartNew()
    $result.status = 'fail'
    $result.stdout = "logs/$($run.stem).stdout.log"
    $result.stderr = "logs/$($run.stem).stderr.log"
    $run.stdout = Join-Path $artifactRoot $result.stdout
    $run.stderr = Join-Path $artifactRoot $result.stderr
    try {
        $run.output = [IO.File]::Open($run.stdout, 'CreateNew', 'Write', 'Read')
        $run.errors = [IO.File]::Open($run.stderr, 'CreateNew', 'Write', 'Read')
        $launch = [Diagnostics.ProcessStartInfo]::new($Command)
        $launch.Arguments = ($Arguments | ForEach-Object { Format-Argument $_ }) -join ' '
        $launch.WorkingDirectory = $Directory
        $launch.UseShellExecute = $false
        $launch.CreateNoWindow = $true
        $launch.RedirectStandardOutput = $true
        $launch.RedirectStandardError = $true
        if ($Isolated) {
            $temp = New-RunDirectory "tmp/$($run.stem)"
            $launch.EnvironmentVariables['TEMP'] = $temp
            $launch.EnvironmentVariables['TMP'] = $temp
        }
        $run.process = [Diagnostics.Process]::Start($launch)
        $run.streams = @($run.process.StandardOutput.BaseStream.CopyToAsync($run.output),
            $run.process.StandardError.BaseStream.CopyToAsync($run.errors))
    } catch {
        $result.message = $_.Exception.Message
    }
    return $run
}

function Test-CheckReady($Run) {
    return (!$Run.process -or $Run.result.message -or $Run.process.HasExited -or
        $Run.clock.Elapsed.TotalSeconds -ge $Run.timeout)
}

function Close-Check($Run) {
    if ($Run.process) {
        if (!$Run.process.HasExited) {
            # Terminate only this invocation and its descendants, including CTest games.
            & "$env:SystemRoot/System32/taskkill.exe" /PID $Run.process.Id /T /F *> $null
            if (!$Run.process.HasExited) {
                $Run.process.Kill()
                $Run.process.WaitForExit()
            }
        }
        $Run.process.Dispose()
        $Run.process = $null
    }
    if ($Run.output) { $Run.output.Dispose() }
    if ($Run.errors) { $Run.errors.Dispose() }
}

function Complete-Check($Run) {
    $result = $Run.result
    try {
        if ($result.status -ne 'skip' -and !$result.message) {
            if (!$Run.process.HasExited) {
                throw "Timed out after $($Run.timeout) seconds. See logs/$($Run.stem).*.log."
            }
            if (![Threading.Tasks.Task]::WaitAll($Run.streams, 5000)) { throw 'Child output streams did not close.' }
            $Run.output.Dispose()
            $Run.errors.Dispose()
            $result.exitCode = $Run.process.ExitCode
            $outLines = @(Get-Content -LiteralPath $Run.stdout -Tail 35 | Where-Object { $_.Trim() })
            $errLines = @(Get-Content -LiteralPath $Run.stderr -Tail 20 | Where-Object { $_.Trim() })
            if ($result.exitCode -ne $result.expectedExit) {
                $key = $outLines | Where-Object { $_ -match '^\s*\d+\s+-\s+.+\((Failed|Timeout|Not Run)\)' } | Select-Object -First 1
                if (!$key) { $key = $errLines | Where-Object { $_ -match '^(\w*Error:|CMake Error|Usage:)' } | Select-Object -First 1 }
                if (!$key) { $key = @($outLines + $errLines) | Select-Object -Last 1 }
                $result.message = "Exit $($result.exitCode), expected $($result.expectedExit). $key"
            } elseif ($Run.expectedMessage -and !(($outLines + $errLines) -match $Run.expectedMessage)) {
                $result.message = "Exit $($result.expectedExit) without the expected message. See logs/$($Run.stem).*.log."
            } else {
                $result.status = 'pass'
                $key = $outLines | Where-Object { $_ -match '% tests passed|windows passed|journals,.*checkpoints|smoke passed|Shell recovery passed|^Laughing Waffle ' } | Select-Object -Last 1
                if (!$key -and $result.expectedExit -eq 0) {
                    $key = $errLines | Where-Object { $_ -match 'smoke passed' } | Select-Object -Last 1
                }
                $result.message = if ($Run.success) { $Run.success } elseif ($key) { $key } else { "Exit $($result.expectedExit)." }
            }
        }
    } catch {
        $result.message = $_.Exception.Message
    } finally {
        Close-Check $Run
        if ($Run.clock) { $result.seconds = [Math]::Round($Run.clock.Elapsed.TotalSeconds, 3) }
    }
    $message = ($result.message -replace '\s+', ' ').Trim()
    $result.message = if ($message.Length -gt 175) { $message.Substring(0, 172) + '...' } else { $message }
    return $result
}

function Invoke-Check {
    param(
        [string]$Stage,
        [string]$Check,
        [string]$Command,
        [string[]]$Arguments,
        [string]$Directory = $repository,
        [int]$TimeoutSeconds = 180,
        [int]$ExpectedExit = 0,
        [string]$ExpectedMessage,
        [string]$Success,
        [string]$Blocked
    )
    $run = Start-Check @PSBoundParameters
    try {
        while (!(Test-CheckReady $run)) { $null = $run.process.WaitForExit(200) }
        $result = Complete-Check $run
    } finally { Close-Check $run }
    Add-Result $result
    return $result.status -eq 'pass'
}

function Invoke-Fixture([string]$Name, [string]$Script, [string]$OutputPath, [string]$Blocked) {
    return Invoke-Check 'fixtures' $Name 'node.exe' @($Script, (Join-Path $fixtures $OutputPath)) `
        -Success "Prepared $OutputPath." -Blocked $Blocked
}

function Invoke-Build([string]$Name) {
    $configured = Invoke-Check $Name 'configure' 'cmake.exe' @('--preset', $Name) `
        -Directory $native -TimeoutSeconds 900 -Success 'Configured preset.'
    $blocked = if (!$configured) { 'Configure failed.' }
    return Invoke-Check $Name 'build' 'cmake.exe' @('--build', '--preset', $Name, '--parallel', '6') `
        -Directory $native -TimeoutSeconds 1800 -Success 'Built preset.' -Blocked $blocked
}

function Invoke-CheckPool($Queue) {
    $active = @{}
    $finished = @{}
    $next = 0
    $report = 0
    try {
        while ($report -lt $Queue.Count) {
            while ($next -lt $Queue.Count -and $active.Count -lt $Jobs) {
                $job = $Queue[$next]
                $check = $job.first
                $active[$next] = @{ run = (Start-Check @check); followUp = $job.followUp; firstResult = $null }
                $next++
            }
            $progress = $false
            foreach ($index in @($active.Keys)) {
                $job = $active[$index]
                if (!(Test-CheckReady $job.run)) { continue }
                $progress = $true
                $result = Complete-Check $job.run
                if ($job.followUp) {
                    $check = $job.followUp
                    if ($result.status -ne 'pass' -and !$check.Blocked) {
                        $check.Blocked = 'Shell smoke did not seed preferences.'
                    }
                    $job.firstResult = $result
                    $job.followUp = $null
                    $job.run = Start-Check @check
                } else {
                    $finished[$index] = @($job.firstResult, $result)
                    $active.Remove($index)
                }
            }
            while ($finished.ContainsKey($report)) {
                foreach ($result in $finished[$report]) { if ($result) { Add-Result $result } }
                $finished.Remove($report)
                $report++
            }
            if (!$progress) { Start-Sleep -Milliseconds 100 }
        }
    } finally {
        foreach ($job in $active.Values) { Close-Check $job.run }
    }
}

function Invoke-AppMatrix($Name, $Game, $Sizes, $Cases, $Blocked) {
    $queue = [Collections.Generic.List[object]]::new()
    foreach ($size in $Sizes) {
        $shellJob = $null
        $shellCapture = $null
        foreach ($case in $Cases) {
            $check = "$($case.name)-$($size[0])x$($size[1])"
            $unavailable = if ($Blocked) { $Blocked } elseif ($case.fixture -and !$fixtureReady[$case.fixture]) {
                "Fixture $($case.fixture) failed."
            }
            $arguments = @('--new-game-ruleset', 'standard', '--seed', '42', '--size') + $size + $case.arguments
            if (!$unavailable -and $case.capture) {
                # Preferences must load the state written by the immediately preceding shell smoke.
                $shot = if ($case.name -eq 'shell-preferences') { $shellCapture } else {
                    New-RunDirectory "captures/$Name-$check"
                }
                if ($case.name -eq 'shell') { $shellCapture = $shot }
                $arguments += @('--capture', $shot)
            }
            $checkSpec = @{ Stage = $Name; Check = $check; Command = $Game; Arguments = $arguments;
                Blocked = $unavailable; Success = $case.success; Isolated = $true }
            if ($case.name -eq 'shell-preferences') {
                $shellJob.followUp = $checkSpec
            } else {
                $job = @{ first = $checkSpec }
                $queue.Add($job)
                if ($case.name -eq 'shell') { $shellJob = $job }
            }
        }
    }
    Invoke-CheckPool $queue
}

function Invoke-FitMatrix($Name, $Game, $Cases, $Blocked) {
    $queue = [Collections.Generic.List[object]]::new()
    $variants = [ordered]@{
        '640x360' = @('--size', '640', '360')
        '892x412' = @('--size', '892', '412')
        'pixel6pro' = @('--device', 'pixel6pro')
        'phone20x9' = @('--device', 'phone20x9')
    }
    foreach ($variant in $variants.Keys) {
        foreach ($case in $Cases) {
            if ($variant -eq '892x412' -and !$case.fitAt892) { continue }
            $unavailable = if ($Blocked) { $Blocked } elseif ($case.fixture -and !$fixtureReady[$case.fixture]) {
                "Fixture $($case.fixture) failed."
            }
            $check = "fit-$variant-$($case.name)"
            $arguments = @('--fit-smoke', '--new-game-ruleset', 'standard') + $variants[$variant] + $case.arguments
            if (!$unavailable -and ($case.capture -or $variant -eq $case.captureAt)) {
                $arguments += @('--capture', (New-RunDirectory "captures/$Name-$check"))
            }
            $queue.Add(@{ first = @{ Stage = $Name; Check = $check; Command = $Game; Arguments = $arguments;
                Blocked = $unavailable; Isolated = $true } })
        }
    }
    Invoke-CheckPool $queue
}

function Invoke-WindowsPackage($Name, $Sizes, $Blocked) {
    $stage = "$Name-package"
    $packageDir = New-RunDirectory $stage
    $build = Join-Path $native "build/$Name"
    $packaged = Invoke-Check $stage 'zip' 'cmake.exe' @("-Dbuild=$build", '-Dconfig=Release',
        "-Dpackage=$packageDir", '-P', (Join-Path $native 'cmake/make-windows-package.cmake')) `
        -TimeoutSeconds 600 -Success 'Created portable ZIP.' -Blocked $Blocked
    # Keep the extracted asset paths within the game's Windows path limit.
    $compiler = if ($Name -eq 'optimized-clang') { 'clang' } else { 'msvc' }
    $extractDir = New-RunDirectory $compiler
    $unavailable = if (!$packaged) { 'Package build failed or was skipped.' }
    $extracted = Invoke-Check $stage 'extract' 'tar.exe' @('-xf',
        (Join-Path $packageDir 'Laughing-Waffle-win64.zip'), '-C', $extractDir) `
        -Success 'Extracted fresh portable ZIP.' -Blocked $unavailable
    $unavailable = if (!$extracted) { 'Portable ZIP was not extracted.' }
    $install = Join-Path $extractDir 'Laughing-Waffle'
    $game = Join-Path $install 'waffle_native_game.exe'
    $originalPath = $env:PATH
    try {
        $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
        $null = Invoke-Check $stage 'version' $game @('--version') -Directory $install `
            -ExpectedMessage '^Laughing Waffle .+ \([a-f0-9]+\)$' -Blocked $unavailable
        foreach ($size in $Sizes) {
            $suffix = "$($size[0])x$($size[1])"
            $argsAtSize = @('--seed', '42', '--size') + $size
            $null = Invoke-Check $stage "smoke-$suffix" $game (@('--smoke') + $argsAtSize) `
                -Directory $install -Blocked $unavailable
            $null = Invoke-Check $stage "settlement-$suffix" $game (@('--settlement-smoke') + $argsAtSize) `
                -Directory $install -Blocked $unavailable
        }
    } finally {
        $env:PATH = $originalPath
    }
}

$mode = if ($Quick) { 'quick' } else { 'full' }
$windows = if ($ShowWindows) { 'shown' } else { 'hidden' }
$referenceCache = if ($ReferenceDirectory) { 'supplied' } elseif ($FreshReference) { 'fresh' } else { 'miss' }
$referenceLease = $null
Write-Host "Native verification ($mode) - artifacts/verify-native/$runName"
$completed = $false
try {
    $env:TEMP = $scratch
    $env:TMP = $scratch
    $env:WAFFLE_TEST_WINDOW = if (!$ShowWindows) { 'hidden' }
    $env:WAFFLE_TEST_SHOW_WINDOWS = if ($ShowWindows) { '1' }
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $setup = [ordered]@{ stage = 'setup'; check = 'toolchain'; status = 'pass';
        seconds = 0; message = 'CMake, CTest and Node are available.'; stdout = 'logs/setup-toolchain.log' }
    try {
        . "$PSScriptRoot/env.ps1" *> (Join-Path $logs 'setup-toolchain.log')
        Get-Command cmake.exe, ctest.exe, node.exe -CommandType Application | Out-Null
    } catch {
        $setup.status = 'fail'
        $setup.message = $_.Exception.Message
    }
    $setup.seconds = [Math]::Round($clock.Elapsed.TotalSeconds, 3)
    Add-Result $setup

    $sizes = ,@('1120', '640')
    if (!$Quick) { $sizes += ,@('640', '360') }
    $cases = @(
        @{ name = 'connected'; arguments = @('--smoke') }
        @{ name = 'settlement'; arguments = @('--settlement-smoke'); capture = !$Quick }
        @{ name = 'interaction'; arguments = @('--interaction-smoke'); capture = !$Quick }
        @{ name = 'run'; arguments = @('--run-smoke'); capture = !$Quick }
        @{ name = 'shell'; arguments = @('--shell-smoke'); capture = $true }
        @{ name = 'shell-preferences'; arguments = @('--shell-preferences'); capture = $true; success = 'Restart preserved the shell settings.' }
    )
    if ($ReferenceDirectory) {
        $clock = [Diagnostics.Stopwatch]::StartNew()
        $corpus = [ordered]@{ stage = 'fixtures'; check = 'reference'; status = 'pass'; seconds = 0;
            source = $ReferenceDirectory; message = 'Using the supplied browser reference corpus.' }
        try {
            $reference = (Get-Item -LiteralPath $ReferenceDirectory).FullName
            foreach ($required in 'traces', 'windows') {
                if (!(Test-Path -LiteralPath (Join-Path $reference $required) -PathType Container)) {
                    throw "Reference corpus is missing its $required directory: $reference"
                }
            }
        } catch {
            $corpus.status = 'fail'
            $corpus.message = $_.Exception.Message
        }
        $corpus.seconds = [Math]::Round($clock.Elapsed.TotalSeconds, 3)
        Add-Result $corpus
        $corpusReady = $corpus.status -eq 'pass'
        $env:WAFFLE_NATIVE_REFERENCE_DIR = $reference
    } else {
        $cacheKey = $null
        $clock = [Diagnostics.Stopwatch]::StartNew()
        try {
            $cacheKey = Get-ReferenceCacheKey $repository
            if ($cacheKey) {
                $cacheRoot = Join-Path $env:LOCALAPPDATA 'WaffleDev/reference-cache'
                $cacheDirectory = Get-Item -LiteralPath ([IO.Directory]::CreateDirectory($cacheRoot).FullName)
                if ($cacheDirectory.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                    throw "Reference cache must be a local directory: $cacheRoot"
                }
                $cacheRoot = $cacheDirectory.FullName
                if (!$FreshReference) { $referenceLease = Open-ReferenceCacheEntry $cacheRoot $cacheKey }
            }
        } catch {
            Write-Warning "Reference cache unavailable. $($_.Exception.Message)"
            $cacheKey = $null
        }
        if ($referenceLease) {
            $referenceCache = 'hit'
            $env:WAFFLE_NATIVE_REFERENCE_DIR = Join-Path $cacheRoot $cacheKey
            Add-Result ([ordered]@{ stage = 'fixtures'; check = 'reference'; status = 'pass';
                seconds = [Math]::Round($clock.Elapsed.TotalSeconds, 3); source = $env:WAFFLE_NATIVE_REFERENCE_DIR;
                message = "Reused browser reference $($cacheKey.Substring(0, 12))." })
            $corpusReady = $true
        } else {
            $env:WAFFLE_NATIVE_REFERENCE_DIR = $reference
            $corpusReady = Invoke-Check 'fixtures' 'reference' 'node.exe' @('native/reference/trace.mjs') `
                -TimeoutSeconds 1800 -Success 'Captured browser traces and step windows.'
            if ($corpusReady -and $cacheKey) {
                try {
                    if ((Get-ReferenceCacheKey $repository) -ceq $cacheKey) {
                        Publish-ReferenceCacheEntry $cacheRoot $cacheKey $reference ([bool]$FreshReference)
                    }
                } catch { Write-Warning "Could not publish the reference cache. $($_.Exception.Message)" }
            }
        }
    }
    $corpusBlocked = if (!$corpusReady) { 'Browser reference capture failed.' }
    $fixtureReady = @{}
    if (!$Quick) {
        $fixtureReady.life = Invoke-Fixture 'life' 'native/src/tests/life_ui_fixture.mjs' 'life'
        $fixtureReady.vassal = Invoke-Fixture 'vassal' 'native/src/tests/vassal_ui_fixture.mjs' 'vassal'
        $fixtureReady.territory = Invoke-Fixture 'territory' 'native/reference/territory-ui-fixture.mjs' 'territory.json'
        $fixtureReady.research = Invoke-Fixture 'research' 'native/reference/research-ui-fixture.mjs' 'research'
        $fixtureReady.time = Invoke-Fixture 'time-inspection' 'native/reference/time-inspection-fixture.mjs' 'time-inspection.json'
        $fixtureReady.depth = Invoke-Fixture 'settlement-depth' 'native/reference/settlement-depth-fixture.mjs' 'settlement-depth.json'
        $fixtureReady.outcome = Invoke-Fixture 'run-outcome' 'native/reference/run-outcome-fixtures.mjs' 'run-outcome' $corpusBlocked
        $cases += @(
            @{ name = 'crest'; arguments = @('--crest-smoke'); capture = $true }
            @{ name = 'chaos'; arguments = @('--chaos-smoke'); capture = $true }
            @{ name = 'research'; arguments = @('--research-smoke'); capture = $true }
            @{ name = 'life'; arguments = @('--life-smoke', (Join-Path $fixtures 'life')); capture = $true; fixture = 'life' }
            @{ name = 'vassal'; arguments = @('--vassal-smoke', (Join-Path $fixtures 'vassal')); capture = $true; fixture = 'vassal' }
            @{ name = 'territory'; arguments = @('--territory-smoke', (Join-Path $fixtures 'territory.json')); capture = $true; fixture = 'territory' }
            @{ name = 'time-inspection'; arguments = @('--time-inspection-smoke', '--load', (Join-Path $fixtures 'time-inspection.json')); capture = $true; fixture = 'time' }
            @{ name = 'settlement-depth'; arguments = @('--settlement-smoke', '--load', (Join-Path $fixtures 'settlement-depth.json')); capture = $true; fixture = 'depth'; fitAt892 = $true }
            @{ name = 'standard-capture'; arguments = @(); capture = $true; success = 'Captured the standard flow.' }
        )
        foreach ($tier in 'silver', 'gold', 'diamond') {
            $cases += @{ name = "research-$tier"; capture = $true; fixture = 'research';
                arguments = @('--research-smoke', '--load', (Join-Path $fixtures "research/research-$tier.json")) }
        }
        foreach ($ending in 'last-tenure', 'territorial-loss') {
            $cases += @{ name = $ending; capture = $true; fixture = 'outcome';
                arguments = @('--run-smoke', '--load', (Join-Path $fixtures "run-outcome/$ending.json")) }
        }
    }

    $fitCases = @(
        @{ name = 'atlas'; arguments = @('--crest-smoke') }
        @{ name = 'settlement'; arguments = @('--settlement-smoke') }
        @{ name = 'shell'; arguments = @('--shell-smoke') }
        @{ name = 'chaos'; arguments = @('--chaos-smoke') }
        @{ name = 'research'; arguments = @('--research-smoke') }
    )
    if (!$Quick) {
        $fitCases[0].captureAt = 'phone20x9'
        $fitCases += @($cases | Where-Object { $_.name -in 'life', 'vassal', 'time-inspection', 'settlement-depth', 'last-tenure', 'territorial-loss' })
    }

    $built = @{}
    $parity = @{}
    foreach ($name in $Preset) {
        $built[$name] = Invoke-Build $name
        $blocked = if (!$built[$name]) { 'Preset build failed or was skipped.' }
        $ctest = @('--preset', $name, '--output-on-failure', '--parallel', '4', '--no-tests=error')
        if ($Quick) { $ctest += @('-E', '(_compact|_640)$') }
        $null = Invoke-Check $name 'ctest' 'ctest.exe' $ctest -Directory $native -TimeoutSeconds 900 -Blocked $blocked
        $game = Join-Path $native "build/$name/waffle_native_game.exe"
        if ($Quick -or $Exhaustive -or $name -eq 'optimized') {
            Invoke-AppMatrix $name $game $sizes $cases $blocked
            Invoke-FitMatrix $name $game $fitCases $blocked
        }
        $releaseUsage = '^Usage: waffle_native_game(?!.*--(?:reload-smoke|force-startup-crash|case\b|export-case|make-starter-cases))'
        $rejectMessage = 'Optimized build rejected the Development flag (exit 2).'
        $release = Invoke-Check $name 'reject-reload-smoke' $game @('--reload-smoke') -ExpectedExit 2 `
            -ExpectedMessage $releaseUsage -Success $rejectMessage -Blocked $blocked
        # Verify the release CLI before giving the executable a flag that crashes Development.
        $crashBlocked = if (!$release) { 'The executable did not confirm optimized CLI behavior.' }
        $null = Invoke-Check $name 'reject-force-startup-crash' $game @('--force-startup-crash') -ExpectedExit 2 `
            -ExpectedMessage $releaseUsage -Success $rejectMessage -Blocked $crashBlocked
        $null = Invoke-Check $name 'reject-dev-case' $game @('--case', 'missing.waffle-case.json') -ExpectedExit 2 `
            -ExpectedMessage $releaseUsage -Success $rejectMessage -Blocked $blocked
        $parity[$name] = Join-Path $native "build/$name/src/sim/waffle_parity.exe"
        $parityBlocked = if ($blocked) { $blocked } else { $corpusBlocked }
        $null = Invoke-Check $name 'step-parity' 'node.exe' @('native/reference/step-windows.mjs', $parity[$name]) -Blocked $parityBlocked
        $null = Invoke-Check $name 'replay-parity' 'node.exe' @('native/reference/replay-windows.mjs', $parity[$name],
            '--out-dir', (Join-Path $artifactRoot "replay/$name")) -TimeoutSeconds 300 -Blocked $parityBlocked
    }
    if ($Preset.Count -eq 2) {
        $blocked = if (!$built.optimized -or !$built['optimized-clang']) { 'Forecast comparison needs both optimized builds.' }
        $null = Invoke-Check 'parity' 'forecast-compilers' 'node.exe' @('native/tools/check-forecast-compiler-parity.mjs',
            $parity.optimized, $parity['optimized-clang'], (Join-Path $artifactRoot 'forecast-parity')) `
            -TimeoutSeconds 300 -Success 'MSVC and Clang matched three seeds through second 32000.' -Blocked $blocked
    }

    if ($Dev) {
        $name = if ($Preset.Count -eq 1 -and $Preset[0] -eq 'optimized-clang') { 'dev-clang' } else { 'dev' }
        $devBuilt = Invoke-Build $name
        $blocked = if (!$devBuilt) { 'Development build failed or was skipped.' }
        $null = Invoke-Check $name 'ctest-reload' 'ctest.exe' @('--preset', $name,
            '-R', '^connected_dev_reload$', '--output-on-failure', '--no-tests=error') `
            -Directory $native -TimeoutSeconds 360 -Blocked $blocked
        $game = Join-Path $native "build/$name/waffle_native_game.exe"
        foreach ($size in $sizes) {
            $suffix = "$($size[0])x$($size[1])"
            $null = Invoke-Check $name "reload-$suffix" $game (@('--reload-smoke', '--seed', '42', '--size') + $size) `
                -TimeoutSeconds 300 -Blocked $blocked
        }
        $null = Invoke-Check $name 'case-round-trips' 'node.exe' @('native/tools/check-dev-cases.mjs',
            $game, (Join-Path $artifactRoot 'dev-cases'), (Join-Path $native "build/$($Preset[0])/waffle_native_game.exe")) `
            -TimeoutSeconds 480 -Blocked $blocked
        # Exercise the launcher with the same isolated video/clipboard
        # backend as check-dev-cases.mjs.
        $originalVideoDriver = $env:SDL_VIDEODRIVER
        $originalRenderDriver = $env:SDL_RENDER_DRIVER
        $originalAudioDriver = $env:SDL_AUDIO_DRIVER
        try {
            $env:SDL_VIDEODRIVER = 'dummy'
            $env:SDL_RENDER_DRIVER = 'software'
            $env:SDL_AUDIO_DRIVER = 'dummy'
            Invoke-FitMatrix $name $game @(@{ name = 'developer'; arguments = @('--case-tools-smoke'); capture = $true }) $blocked
        } finally {
            $env:SDL_VIDEODRIVER = $originalVideoDriver
            $env:SDL_RENDER_DRIVER = $originalRenderDriver
            $env:SDL_AUDIO_DRIVER = $originalAudioDriver
        }
    }
    if ($Package) {
        foreach ($name in $Preset) {
            $blocked = if (!$built[$name]) { 'Preset build failed or was skipped.' }
            Invoke-WindowsPackage $name $sizes $blocked
        }
    }
    $completed = $true
} catch {
    Add-Result ([ordered]@{ stage = 'runner'; check = 'unexpected-error'; status = 'fail';
        seconds = 0; message = $_.Exception.Message })
} finally {
    if ($referenceLease) { $referenceLease.Dispose() }
    foreach ($key in [Environment]::GetEnvironmentVariables('Process').Keys) {
        if (!$environment.Contains($key)) { [Environment]::SetEnvironmentVariable($key, $null, 'Process') }
    }
    foreach ($key in $environment.Keys) {
        if ([Environment]::GetEnvironmentVariable($key, 'Process') -cne $environment[$key]) {
            [Environment]::SetEnvironmentVariable($key, $environment[$key], 'Process')
        }
    }
    $totals = [ordered]@{ pass = 0; fail = 0; skip = 0 }
    $stages = [ordered]@{}
    foreach ($result in $results) {
        $totals[$result.status]++
        $stages[$result.stage] += $result.seconds
    }
    $seconds = [Math]::Round($timer.Elapsed.TotalSeconds, 3)
    $summary = [ordered]@{ mode = $mode; presets = $Preset; dev = [bool]$Dev; package = [bool]$Package;
        windows = $windows; jobs = $Jobs; referenceCache = $referenceCache; exhaustive = [bool]$Exhaustive;
        startedUtc = $started.ToString('o'); seconds = $seconds; completed = $completed;
        totals = $totals; stageSeconds = $stages; checks = $results.ToArray() }
    $json = $summary | ConvertTo-Json -Depth 8
    [IO.File]::WriteAllText((Join-Path $artifactRoot 'summary.json'), $json + [Environment]::NewLine)
    Write-Host ('{0} passed, {1} failed, {2} skipped in {3:F2}s. Summary: artifacts/verify-native/{4}/summary.json' -f `
        $totals.pass, $totals.fail, $totals.skip, $seconds, $runName)
}
if (!$completed -or $totals.fail) { exit 1 }
exit 0
