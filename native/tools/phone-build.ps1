[CmdletBinding(DefaultParameterSetName = 'Serve')]
param(
    [Parameter(ParameterSetName = 'Serve')]
    [ValidateRange(1024, 65535)]
    [int]$Port = 5200,
    [Parameter(Mandatory, ParameterSetName = 'Install')]
    [switch]$Install,
    [Parameter(ParameterSetName = 'Install')]
    [string]$Serial,
    [Parameter(Mandatory, ParameterSetName = 'Build')]
    [switch]$BuildOnly,
    [ValidateSet('arm64-v8a', 'x86_64')]
    [string]$Abi = 'arm64-v8a',
    [string]$OutputDirectory = '',
    [switch]$Dev,
    [string]$CasesDirectory = ''
)

$ErrorActionPreference = 'Stop'
$mode = $PSCmdlet.ParameterSetName
$native = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $native
$output = if ($OutputDirectory) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory) }
    else { Join-Path $repo 'artifacts/native-phone' }
$cases = if ($CasesDirectory) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($CasesDirectory) }
    else { Join-Path $repo 'artifacts/native-cases' }

if ($mode -eq 'Serve') {
    $node = (Get-Command node.exe -CommandType Application).Source
}
if ($mode -eq 'Install') {
    $adb = Join-Path $native '.tools/android-sdk/platform-tools/adb.exe'
    if (-not (Test-Path -LiteralPath $adb -PathType Leaf)) {
        $adb = (Get-Command adb.exe -CommandType Application -ErrorAction SilentlyContinue).Source
    }
    if (-not $adb) { throw 'Install Android SDK Platform Tools or use the LAN install page.' }
}

function Get-Commit {
    $value = & git -C $repo rev-parse --verify HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Could not read the checkout commit.' }
    return $value
}

# Bootstrap shares generated Gradle inputs and outputs across both ABIs in this checkout.
$lockDirectory = Join-Path $native 'build'
New-Item -ItemType Directory -Force -Path $lockDirectory | Out-Null
try {
    $buildLock = [IO.File]::Open((Join-Path $lockDirectory 'phone-build.lock'), 'OpenOrCreate', 'Write', 'None')
} catch {
    throw "Could not lock the Android build directory. Finish any running phone build and retry. $_"
}
try {
    $version = (Get-Content -LiteralPath (Join-Path $repo 'package.json') -Raw | ConvertFrom-Json).version
    $commit = Get-Commit
    $localChanges = & git -C $repo status --porcelain
    if ($LASTEXITCODE -ne 0) { throw 'Could not check for local changes.' }

    $build = Join-Path $output "build/$Abi"
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'bootstrap-android.ps1') -Abi $Abi -OutputDirectory $build
    if ($LASTEXITCODE -ne 0) { throw "Android build failed. See $build/bootstrap.log." }
    if ((Get-Commit) -ne $commit) { throw 'The checkout commit changed during the build. Run the phone build again.' }

    $builtAt = [DateTime]::UtcNow
    $stamp = $builtAt.ToString('yyyyMMddTHHmmssfffZ')
    $package = Join-Path $output "$Abi/$stamp"
    New-Item -ItemType Directory -Force -Path $package | Out-Null
    $suffix = if ($localChanges) { '-local' } else { '' }
    $apk = Join-Path $package "Laughing-Waffle-$version-$($commit.Substring(0, 12))$suffix-$Abi.apk"
    Move-Item -LiteralPath (Join-Path $build 'app-debug.apk') -Destination $apk
    Write-Host "APK $apk"
    $devApk = $null
    if ($Dev) {
        $devBuild = Join-Path $output "build/$Abi-dev"
        & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'bootstrap-android.ps1') -Abi $Abi -OutputDirectory $devBuild -Dev
        if ($LASTEXITCODE -ne 0) { throw "Android developer build failed. See $devBuild/bootstrap.log." }
        if ((Get-Commit) -ne $commit) { throw 'The checkout commit changed during the build. Run the phone build again.' }
        $devApk = Join-Path $package "Laughing-Waffle-$version-$($commit.Substring(0, 12))$suffix-$Abi-dev.apk"
        Move-Item -LiteralPath (Join-Path $devBuild 'app-debug.apk') -Destination $devApk
        New-Item -ItemType Directory -Force -Path $cases | Out-Null
        $bundled = Join-Path $native 'android/app/build/generated/dev-case-assets/cases'
        Copy-Item -Path (Join-Path $bundled '*.waffle-case.json') -Destination $cases -Force
        Write-Host "Development APK $devApk"
    }
} finally {
    $buildLock.Dispose()
}

if ($mode -eq 'Install') {
    $device = if ($Serial) { @('-s', $Serial) } else { @() }
    $selectedApk = if ($Dev) { $devApk } else { $apk }
    $activity = if ($Dev) { 'org.waffle.nativedemo.dev/org.waffle.nativedemo.DevWaffleActivity' }
        else { 'org.waffle.nativedemo/.WaffleActivity' }
    & $adb @device install -r $selectedApk
    if ($LASTEXITCODE -ne 0) { throw 'APK update failed. Check adb devices -l and the installer error above.' }
    $launch = & $adb @device shell am start -W -n $activity
    $launch | Write-Host
    if ($LASTEXITCODE -ne 0 -or -not ($launch -match '^Status: ok\s*$')) {
        throw 'APK installed, but the game did not launch.'
    }
} elseif ($mode -eq 'Serve') {
    $preferredAddress = Get-NetIPConfiguration -ErrorAction SilentlyContinue |
        Where-Object IPv4DefaultGateway |
        ForEach-Object { $_.IPv4Address.IPAddress } |
        Select-Object -First 1
    $serverArgs = @($apk, $version, $commit, $builtAt.ToString('o'), $Abi, $Port)
    $serverArgs += if ($preferredAddress) { $preferredAddress } else { '-' }
    if ($Dev) { $serverArgs += @($devApk, $cases) }
    & $node (Join-Path $PSScriptRoot 'phone-install-server.mjs') @serverArgs
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
