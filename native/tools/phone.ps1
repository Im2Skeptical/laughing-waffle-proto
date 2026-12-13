<#
.SYNOPSIS
Deploys the native game to an Android phone over adb, choosing the fastest lane.

.DESCRIPTION
Two apps install side by side. Both pack every asset:
  org.waffle.nativedemo      "Laughing Waffle", the player app.
  org.waffle.nativedemo.dev  "Laughing Waffle Dev": developer cases, and reads
                             UI and art from an overlay folder first, which
                             this script and the in-app updater keep in sync.

Lanes for the dev app (auto picks whichever are stale on the phone):
  code  C++/Java/Gradle inputs changed: incremental Gradle build, adb install.
  ui    RML/RCSS/font/opening config changed: push only the changed files.
  art   Shared artwork changed: push only the changed files.
Other actions:
  player  Build and install the player app (archived under artifacts/phone/apks).
          "full" is an alias.
  publish Build both apps and publish them, with UI and art, to the desktop
          store (%LOCALAPPDATA%\WaffleDev) as slot -Slot (default: the
          branch). The dev app pulls it from dev-update-server.mjs over
          Tailscale or the LAN, and can install the player app from it. APKs
          are published as pieces, so the phone downloads only changed
          entries. -SkipPlayer publishes the dev app only. Needs no phone.
  launch  Restart the dev app and capture its log.
  logs    Capture the current log without restarting.
  status  Compare local inputs with the phone's deploy record. Changes nothing.

The phone's deploy record (overlay/deploy.json) stores per-lane hashes and the
branch; the dev title screen shows them. Logs and records for each run go to
artifacts/phone/<timestamp>/.

.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1
.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Connect 100.64.0.7:41234
#>
[CmdletBinding()]
param(
	[ValidateSet('auto', 'code', 'ui', 'art', 'player', 'full', 'launch', 'logs', 'status', 'publish')]
	[string]$Lane = 'auto',
	[string]$Serial = $env:ANDROID_SERIAL,
	# Wireless debugging: host:port shown under Developer options > Wireless debugging.
	[string]$Connect,
	# One-time wireless pairing: host:port from "Pair device with pairing code". adb asks for the code.
	[string]$Pair,
	[int]$LogSeconds = 10,
	# Redeploy the selected lanes even when the phone's record matches.
	[switch]$Force,
	[switch]$NoLaunch,
	# Publish slot name; defaults to the branch. Letters, digits, '.', '_' and '-'.
	[string]$Slot,
	# Publish labels override build-profile.json and the readable branch name.
	[string]$Title,
	[string]$Note,
	[string]$Store = (Join-Path $env:LOCALAPPDATA 'WaffleDev'),
	[ValidateRange(1, 65535)][int]$Port = 5190,
	# Publish the dev app only (skips the player build).
	[switch]$SkipPlayer,
	# adb executable; defaults to the project SDK's platform-tools.
	[string]$Adb
)

$ErrorActionPreference = 'Stop'
$native = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $native
$tools = Join-Path $native '.tools'
$android = Join-Path $native 'android'
$profilePath = Join-Path $native 'build-profile.json'
$titleOverride = $PSBoundParameters.ContainsKey('Title')
$noteOverride = $PSBoundParameters.ContainsKey('Note')
$sdk = Join-Path $tools 'android-sdk'
$adb = if ($Adb) { $Adb } else { Join-Path $sdk 'platform-tools\adb.exe' }
if ($Lane -eq 'full') { $Lane = 'player' }
$packages = @{ dev = 'org.waffle.nativedemo.dev'; player = 'org.waffle.nativedemo' }
$activities = @{
	'org.waffle.nativedemo.dev' = 'org.waffle.nativedemo.DevWaffleActivity'
	'org.waffle.nativedemo'     = 'org.waffle.nativedemo.WaffleActivity'
}
$overlay = "/sdcard/Android/data/$($packages.dev)/files/overlay"
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$outDir = Join-Path $repo "artifacts\phone\$stamp"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$clock = [Diagnostics.Stopwatch]::StartNew()

function Write-Step([string]$Message) {
	Write-Host ("[{0,6:0.0}s] {1}" -f $clock.Elapsed.TotalSeconds, $Message)
}

# ---- Desktop update store (shared with dev-update-server.mjs) --------------

. (Join-Path $PSScriptRoot 'dev-update-store.ps1')
$store = [IO.Path]::GetFullPath($Store)
$updatePort = $Port

function Get-UpdateKey {
	$path = Join-Path $store 'key.txt'
	if (-not (Test-Path -LiteralPath $path)) {
		New-Item -ItemType Directory -Force -Path $store | Out-Null
		$bytes = New-Object byte[] 24
		[Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
		[IO.File]::WriteAllText($path, (-join ($bytes | ForEach-Object { $_.ToString('x2') })))
	}
	return (Get-Content -LiteralPath $path -Raw).Trim()
}

# Tailscale first (works away from home), then the LAN address of the default route.
function Get-UpdateUrls {
	$urls = @()
	$tailscale = Get-Command tailscale -ErrorAction SilentlyContinue
	$fallback = 'C:\Program Files\Tailscale\tailscale.exe'
	if (-not $tailscale -and (Test-Path -LiteralPath $fallback)) { $tailscale = Get-Command $fallback }
	if ($tailscale) {
		$previous = $ErrorActionPreference
		$ErrorActionPreference = 'Continue'
		try { $ip = "$(& $tailscale.Source ip -4 2>$null | Select-Object -First 1)".Trim() } finally { $ErrorActionPreference = $previous }
		if ($ip -match '^\d+\.\d+\.\d+\.\d+$') { $urls += "http://${ip}:$updatePort" }
	}
	$route = Get-NetRoute -DestinationPrefix '0.0.0.0/0' -ErrorAction SilentlyContinue |
		Sort-Object { $_.RouteMetric + $_.InterfaceMetric } | Select-Object -First 1
	if ($route) {
		$lan = Get-NetIPAddress -InterfaceIndex $route.ifIndex -AddressFamily IPv4 -ErrorAction SilentlyContinue | Select-Object -First 1
		if ($lan) { $urls += "http://$($lan.IPAddress):$updatePort" }
	}
	return ,$urls
}

function Get-SlotName {
	$name = if ($Slot) { $Slot } else { Get-GitText @('rev-parse', '--abbrev-ref', 'HEAD') }
	$name = ($name -replace '[^A-Za-z0-9._-]', '-').Trim('-')
	if (-not $name) { $name = 'default' }
	if ($name.Length -gt 120) { throw 'Slot name must be at most 120 characters. Use -Slot to set a shorter name.' }
	return $name
}

# Baked into the dev APK as assets/dev/update.json. The code hash lets the app
# tell whether a published build needs a new APK.
function Write-DevConfig([string]$CodeHash, [string]$BuildTitle) {
	$directory = Join-Path $native 'build\android-assets\devconfig\dev'
	New-Item -ItemType Directory -Force -Path $directory | Out-Null
	$config = [ordered]@{
		format   = 'waffle-dev-config'
		version  = 1
		urls     = Get-UpdateUrls
		key      = Get-UpdateKey
		codeHash = $CodeHash
		slot     = Get-SlotName
		branch   = Get-GitText @('rev-parse', '--abbrev-ref', 'HEAD')
		title    = $BuildTitle
	}
	$path = Join-Path $directory 'update.json'
	$text = $config | ConvertTo-Json -Depth 4
	if (-not (Test-Path -LiteralPath $path) -or [IO.File]::ReadAllText($path) -ne $text) {
		[IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding $false))
	}
}

# ---- Toolchain -------------------------------------------------------------

function Initialize-Toolchain {
	$ready = (Test-Path -LiteralPath (Join-Path $android 'local.properties')) -and
		(Test-Path -LiteralPath (Join-Path $tools 'android-debug.keystore')) -and
		(Test-Path -LiteralPath (Join-Path $tools 'src\SDL3-3.4.20\android-project')) -and
		(Test-Path -LiteralPath (Join-Path $sdk 'platforms\android-35\android.jar'))
	if (-not $ready) {
		Write-Step 'toolchain incomplete; running bootstrap-android.ps1 -SetupOnly'
		& (Join-Path $PSScriptRoot 'bootstrap-android.ps1') -SetupOnly -Store $store -OutputDirectory (Join-Path $outDir 'bootstrap')
	}
	if (-not (Test-Path -LiteralPath $adb)) {
		Write-Step 'installing platform-tools (adb)'
		$sdkmanager = Join-Path $sdk 'cmdline-tools\latest\bin\sdkmanager.bat'
		cmd.exe /c "`"$sdkmanager`" --sdk_root=`"$sdk`" platform-tools > `"$(Join-Path $outDir 'platform-tools.log')`" 2>&1"
		if (-not (Test-Path -LiteralPath $adb)) { throw "platform-tools install failed; see $outDir\platform-tools.log" }
	}
	$env:JAVA_HOME = Join-Path $tools 'jdk-17.0.21+9'
	$env:ANDROID_HOME = $sdk
	$env:ANDROID_SDK_ROOT = $sdk
	$env:GRADLE_USER_HOME = Join-Path $tools 'gradle-user'
	$env:PATH = "$(Join-Path $env:JAVA_HOME 'bin');$(Join-Path $tools 'cmake\bin');$(Join-Path $tools 'ninja');$env:PATH"
}

# ---- Hashing ---------------------------------------------------------------

$hashCachePath = Join-Path $native 'build\android-assets\.phone-hash-cache.json'
$hashCache = @{}
$hashCacheDirty = $false
if (Test-Path -LiteralPath $hashCachePath) {
	try {
		(Get-Content -LiteralPath $hashCachePath -Raw | ConvertFrom-Json).PSObject.Properties |
			ForEach-Object { $hashCache[$_.Name] = $_.Value }
	} catch { $hashCache = @{} }
}

function Get-FileSha([IO.FileInfo]$File) {
	$key = "$($File.FullName)|$($File.Length)|$($File.LastWriteTimeUtc.Ticks)"
	if ($hashCache.ContainsKey($key)) { return $hashCache[$key] }
	$hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $File.FullName).Hash.ToLowerInvariant()
	$hashCache[$key] = $hash
	$script:hashCacheDirty = $true
	return $hash
}

function Get-TextSha([string]$Text) {
	$sha = [Security.Cryptography.SHA256]::Create()
	try {
		return -join ($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($Text)) | ForEach-Object { $_.ToString('x2') })
	} finally { $sha.Dispose() }
}

# Returns @{ hash = aggregate; files = ordered relative path -> sha256 }.
function Get-Manifest([string]$Root, [IO.FileInfo[]]$Files) {
	$prefix = [IO.Path]::GetFullPath($Root).TrimEnd('\') + '\'
	$entries = @{}
	foreach ($file in $Files) {
		$entries[$file.FullName.Substring($prefix.Length).Replace('\', '/')] = Get-FileSha $file
	}
	$keys = [string[]]@($entries.Keys)
	[Array]::Sort($keys, [StringComparer]::Ordinal)
	$ordered = [ordered]@{}
	$lines = foreach ($key in $keys) { $ordered[$key] = $entries[$key]; "$key $($entries[$key])" }
	return @{ hash = (Get-TextSha ($lines -join "`n")); files = $ordered }
}

function Get-CodeManifest {
	$skip = '\\android\\(app\\build|app\\\.cxx|\.gradle|build)\\'
	$files = @(
		Get-ChildItem -LiteralPath (Join-Path $native 'src'), (Join-Path $native 'cmake'), (Join-Path $android 'app\src') -Recurse -File
		Get-Item -LiteralPath (Join-Path $native 'CMakeLists.txt'), (Join-Path $repo 'package.json'),
			(Join-Path $android 'build.gradle'), (Join-Path $android 'settings.gradle'),
			(Join-Path $android 'gradle.properties'), (Join-Path $android 'app\build.gradle')
		if (Test-Path -LiteralPath $profilePath) { Get-Item -LiteralPath $profilePath }
	) | Where-Object { $_.FullName -notmatch $skip }
	$manifest = Get-Manifest $repo $files
	return @{ hash = $manifest.hash }
}

# ---- adb -------------------------------------------------------------------

$deviceArgs = @()

function Invoke-AdbRaw {
	$previous = $ErrorActionPreference
	$ErrorActionPreference = 'Continue'
	try {
		$all = @(& $adb @script:deviceArgs @args 2>&1)
		$code = $LASTEXITCODE
	} finally { $ErrorActionPreference = $previous }
	# Keep stdout separate so stderr warnings never leak into parsed values.
	$output = @($all | Where-Object { $_ -isnot [Management.Automation.ErrorRecord] } | ForEach-Object { "$_" })
	$errors = @($all | Where-Object { $_ -is [Management.Automation.ErrorRecord] } | ForEach-Object { "$_" })
	return [pscustomobject]@{ Code = $code; Output = $output; Text = (@($output) + @($errors)) -join "`n" }
}

function Invoke-Adb {
	$result = Invoke-AdbRaw @args
	if ($result.Code -ne 0) { throw "adb $($args -join ' ') failed ($($result.Code)):`n$($result.Text)" }
	return $result.Output
}

function Select-Device {
	if ($Pair) {
		Write-Step "pairing with $Pair (enter the code shown on the phone)"
		& $adb pair $Pair
		if ($LASTEXITCODE -ne 0) { throw "adb pair $Pair failed" }
	}
	if ($Connect) {
		$result = Invoke-AdbRaw connect $Connect
		Write-Step "adb connect $Connect -> $($result.Text.Trim())"
		if ($result.Text -notmatch 'connected to') { throw "Could not connect to $Connect. Check Wireless debugging is on and the port is current." }
		if (-not $Serial) { $script:Serial = $Connect }
	}
	$lines = Invoke-Adb devices -l
	$online = @($lines | ForEach-Object { if ($_ -match '^(\S+)\s+device(\s|$)') { $Matches[1] } })
	$unauthorized = @($lines | Where-Object { $_ -match '\sunauthorized(\s|$)' })
	if (-not $online.Count) {
		$hints = @('No online adb device.')
		if ($unauthorized.Count) { $hints += 'A phone is connected but unauthorized: accept the USB debugging prompt on the phone.' }
		if (Get-Process -Name 'HiSuite*' -ErrorAction SilentlyContinue) { $hints += 'Huawei HiSuite is running and may hold the adb interface. Stop it first.' }
		$hints += 'Enable Developer options > USB debugging, or use -Connect host:port for Wireless debugging.'
		throw ($hints -join "`n")
	}
	if (-not $Serial -and $online.Count -eq 1) { $script:Serial = $online[0] }
	if (-not $Serial -or $Serial -notin $online) {
		throw "Several devices are online ($($online -join ', ')). Pick one with -Serial or ANDROID_SERIAL."
	}
	$script:deviceArgs = @('-s', $Serial)
	$abi = (Invoke-Adb shell getprop ro.product.cpu.abi | Select-Object -First 1).Trim()
	$api = [int]((Invoke-Adb shell getprop ro.build.version.sdk | Select-Object -First 1).Trim())
	$model = (Invoke-Adb shell getprop ro.product.model | Select-Object -First 1).Trim()
	if ($abi -ne 'arm64-v8a' -or $api -lt 31) { throw "Expected an API 31+ arm64 device, got API $api / $abi." }
	Write-Step "device $Serial ($model, API $api)"
}

function Get-DeviceRecord {
	$result = Invoke-AdbRaw shell cat "$overlay/deploy.json"
	if ($result.Code -ne 0 -or -not $result.Text.Trim().StartsWith('{')) { return $null }
	try { return $result.Text | ConvertFrom-Json } catch { return $null }
}

function Test-Installed([string]$Package) {
	return (Invoke-AdbRaw shell pm path $Package).Text -match 'package:'
}

# ---- Build and deploy ------------------------------------------------------

function Invoke-Gradle([string[]]$Task) {
	$log = Join-Path $outDir "gradle-$(($Task -join '-').Replace(':', '')).log"
	Write-Step "gradle $($Task -join ' ') (log: $log)"
	# AGP reuses an existing APK and leaves padding where entries changed (a
	# 75 MB APK grew to 104 MB). A fresh container costs a few seconds.
	foreach ($name in $Task) {
		if ($name -match '^:app:assemble(\w+)Debug$') {
			$flavor = $Matches[1].ToLowerInvariant()
			Remove-Item -LiteralPath (Join-Path $android "app\build\outputs\apk\$flavor\debug\app-$flavor-debug.apk") -ErrorAction SilentlyContinue
		}
	}
	# The daemon keeps later incremental builds fast; gradle.properties disables
	# it for the one-off bootstrap build. A daemon that this build starts must
	# not inherit this script's handles: a caller capturing the output would wait
	# for it to exit. Start-Process without redirection uses ShellExecute, which
	# passes the environment but no handles; cmd writes the logs.
	# Wait on the cmd process handle only: Start-Process -Wait also waits for
	# descendants, which includes the daemon.
	# Gradle needs its folder as the working directory. Call gradlew by full path:
	# cmd may be told not to run programs from the current folder by bare name.
	# -PwaffleUpdateConfig packs dev/update.json (the store key) into the dev APK.
	$command = "cd /d `"$android`" && `"$(Join-Path $android 'gradlew.bat')`" $($Task -join ' ') -PwaffleUpdateConfig --daemon --console=plain > `"$log`" 2> `"$log.err`""
	$process = Start-Process -FilePath cmd.exe -ArgumentList "/d /s /c `"$command`"" -WindowStyle Hidden -PassThru
	$null = $process.Handle
	$process.WaitForExit()
	if ($process.ExitCode -ne 0) {
		Get-Content -LiteralPath $log -Tail 30 | Write-Host
		Get-Content -LiteralPath "$log.err" -Tail 20 | Write-Host
		throw "gradle $($Task -join ' ') failed ($($process.ExitCode)); see $log"
	}
}

# The dev APK bundles starter cases (waffle-dev://starter/...) made by the
# Windows game, as bootstrap-android.ps1 -Dev does. Builds it once if missing.
function Update-DevCases {
	$exe = Join-Path $native 'build\dev\waffle_native_game.exe'
	$cases = Join-Path $android 'app\build\generated\dev-case-assets\cases'
	if (-not (Test-Path -LiteralPath $exe)) {
		Write-Step 'building the Windows game to generate starter cases (once)'
		Push-Location $native
		try {
			& {
				. (Join-Path $PSScriptRoot 'env.ps1')
				& cmake --preset dev | Out-Null
				if ($LASTEXITCODE -ne 0) { throw "cmake --preset dev failed: $LASTEXITCODE" }
				& cmake --build --preset dev --target waffle_native_game | Out-Null
				if ($LASTEXITCODE -ne 0) { throw "Windows game build failed: $LASTEXITCODE" }
			}
		} finally { Pop-Location }
	}
	& $exe --make-starter-cases $cases | Out-Null
	if ($LASTEXITCODE -ne 0) { throw "Starter case generation failed: $LASTEXITCODE" }
}

function Build-DevApk([string[]]$Also = @()) {
	Update-DevCases
	Invoke-Gradle (@(':app:assembleDevDebug') + $Also)
}

function Install-Apk([string]$Apk) {
	$mb = [math]::Round((Get-Item -LiteralPath $Apk).Length / 1MB, 1)
	Write-Step "adb install $([IO.Path]::GetFileName($Apk)) ($mb MB)"
	# -d: older phone installs used versionCode 1 or a newer branch's version.
	$result = Invoke-AdbRaw install -r -d $Apk
	if ($result.Code -ne 0 -or $result.Text -notmatch 'Success') {
		if ($result.Text -match 'INSTALL_FAILED_UPDATE_INCOMPATIBLE') {
			throw "The installed app has a different signing key. Uninstalling deletes its saves, so do it by hand if intended:`n  adb uninstall <package>`n$($result.Text)"
		}
		throw "adb install failed:`n$($result.Text)"
	}
}

function Sync-Overlay([string]$Name, [string]$Root, $Manifest, $Previous) {
	$remoteFiles = @{}
	if ($Previous -and $Previous.files) { $Previous.files.PSObject.Properties | ForEach-Object { $remoteFiles[$_.Name] = $_.Value } }
	$changed = @($Manifest.files.Keys | Where-Object { $remoteFiles[$_] -ne $Manifest.files[$_] })
	$removed = @($remoteFiles.Keys | Where-Object { -not $Manifest.files.Contains($_) })
	Invoke-Adb shell mkdir -p $overlay | Out-Null
	if (-not $remoteFiles.Count -or $changed.Count -gt 24) {
		$mb = [math]::Round(((Get-ChildItem -LiteralPath $Root -Recurse -File | Measure-Object Length -Sum).Sum) / 1MB, 1)
		Write-Step "$Name lane: pushing all $($Manifest.files.Count) files ($mb MB)"
		foreach ($entry in Get-ChildItem -LiteralPath $Root) { Invoke-Adb push $entry.FullName "$overlay/" | Out-Null }
	} else {
		Write-Step "$Name lane: pushing $($changed.Count) changed, removing $($removed.Count)"
		$dirs = @($changed | ForEach-Object { "$overlay/" + ($_ -replace '/[^/]+$', '') } | Sort-Object -Unique)
		if ($dirs.Count) { Invoke-Adb shell mkdir -p @dirs | Out-Null }
		foreach ($relative in $changed) {
			Invoke-Adb push (Join-Path $Root $relative.Replace('/', '\')) "$overlay/$relative" | Out-Null
		}
	}
	foreach ($relative in $removed) { Invoke-Adb shell rm -f "$overlay/$relative" | Out-Null }
}

function Get-GitText([string[]]$GitArgs) {
	$previous = $ErrorActionPreference
	$ErrorActionPreference = 'Continue'
	try { $text = (& git -C $repo @GitArgs 2>$null | Select-Object -First 1) } finally { $ErrorActionPreference = $previous }
	if ($text) { return "$text".Trim() } else { return '' }
}

function Save-DeviceRecord($Lanes) {
	$dirty = (& git -C $repo status --porcelain 2>$null | Select-Object -First 1)
	$record = [ordered]@{
		format     = 'waffle-phone-deploy'
		version    = 1
		appVersion = (Get-Content -LiteralPath (Join-Path $repo 'package.json') -Raw | ConvertFrom-Json).version
		slot       = Get-SlotName
		branch     = Get-GitText @('rev-parse', '--abbrev-ref', 'HEAD')
		revision   = (Get-GitText @('rev-parse', '--short', 'HEAD')) + $(if ($dirty) { '+dirty' } else { '' })
		source     = 'adb'
		deployedAt = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
		lanes      = $Lanes
	}
	$path = Join-Path $outDir 'deploy.json'
	[IO.File]::WriteAllText($path, ($record | ConvertTo-Json -Depth 6), (New-Object Text.UTF8Encoding $false))
	Invoke-Adb push $path "$overlay/deploy.json" | Out-Null
	# Folders adb creates are shell:ext_data_rw 2770 and the app is not in that
	# group, so it could not enter them (seen on a Pixel 6 Pro, API 37). The
	# in-app updater also writes here. Folders the app made belong to it.
	Invoke-Adb shell "find $overlay -type d -user shell -exec chmod 0777 {} + 2>/dev/null; true" | Out-Null
}

function Start-App([string]$Package) {
	Invoke-Adb shell am force-stop $Package | Out-Null
	Invoke-Adb logcat -c | Out-Null
	Write-Step "starting $Package"
	# A dozing screen pauses the activity straight after launch.
	Invoke-Adb shell input keyevent KEYCODE_WAKEUP | Out-Null
	Invoke-Adb shell am start -W -n "$Package/$($activities[$Package])" | Out-Null
	Save-Log $Package $LogSeconds
}

function Save-Log([string]$Package, [int]$Wait) {
	if ($Wait -gt 0) {
		Write-Step "capturing log for $Wait s"
		Start-Sleep -Seconds $Wait
	}
	$running = (Invoke-AdbRaw shell pidof $Package).Text.Trim()
	$all = Invoke-Adb logcat -d -v threadtime
	$full = Join-Path $outDir 'logcat-full.txt'
	$filtered = Join-Path $outDir 'logcat.txt'
	[IO.File]::WriteAllLines($full, [string[]]$all)
	$relevant = @($all | Where-Object { $_ -match "SDL|N04E|AndroidRuntime|DEBUG|libc|waffle|$([regex]::Escape($Package))" })
	[IO.File]::WriteAllLines($filtered, [string[]]$relevant)
	# Only the app's own processes count; system_server also logs warnings
	# that name the package, for example when the old window closes.
	$packagePattern = [regex]::Escape($Package)
	$pids = @($all | ForEach-Object { if ($_ -match "Start proc (\d+):$packagePattern[/ ]") { $Matches[1] } })
	if ($running) { $pids += $running -split '\s+' }
	$crash = @($relevant | Where-Object {
		$_ -match 'FATAL EXCEPTION|Fatal signal|Abort message' -or
		($_ -match '^\S+\s+\S+\s+(\d+)\s+\d+\s+(\w)\s+(\S+)' -and $Matches[1] -in $pids -and
			($Matches[2] -eq 'F' -or ($Matches[2] -eq 'E' -and $Matches[3] -like 'SDL*') -or
				$_ -match 'Could not read|terminate called|Exception'))
	})
	if ($crash.Count) {
		Write-Host "PROBLEM: $Package logged errors. First lines:" -ForegroundColor Red
		$crash | Select-Object -First 8 | Write-Host
	}
	$state = if ($running) { "running (pid $running)" } else { 'NOT running' }
	Write-Step "$Package is $state. Log: $filtered"
	if (-not $running -or $crash.Count) { $script:exitCode = 1 }
}

# ---- Main ------------------------------------------------------------------

$exitCode = 0
Initialize-Toolchain
if ($Lane -ne 'publish') { Select-Device }

if ($Lane -eq 'logs') { Save-Log $packages.dev 0; exit $exitCode }
if ($Lane -eq 'launch') { Start-App $packages.dev; exit $exitCode }

$staged = & (Join-Path $PSScriptRoot 'android-stage.ps1') -ToolsRoot $tools
$local = @{
	code = Get-CodeManifest
	ui   = Get-Manifest $staged.Base (Get-ChildItem -LiteralPath $staged.Base -Recurse -File)
	art  = Get-Manifest $staged.Art (Get-ChildItem -LiteralPath $staged.Art -Recurse -File)
}
if ($hashCacheDirty) {
	[IO.File]::WriteAllText($hashCachePath, ($hashCache | ConvertTo-Json -Compress), (New-Object Text.UTF8Encoding $false))
}
Write-Step ('local code {0} - ui {1} - art {2}' -f $local.code.hash.Substring(0, 7), $local.ui.hash.Substring(0, 7), $local.art.hash.Substring(0, 7))

if ($Lane -eq 'publish') {
	$slotName = Get-SlotName
	$branch = Get-GitText @('rev-parse', '--abbrev-ref', 'HEAD')
	$profile = if (Test-Path -LiteralPath $profilePath) {
		Get-Content -LiteralPath $profilePath -Raw -Encoding UTF8 | ConvertFrom-Json
	}
	$buildTitle = if ($titleOverride) { $Title } elseif ($profile.title) { $profile.title } else { Get-WaffleBuildTitle $branch }
	$buildNote = if ($noteOverride) { $Note } else { [string]$profile.note }
	Write-DevConfig $local.code.hash $buildTitle
	if ($SkipPlayer) { Build-DevApk } else { Build-DevApk @(':app:assemblePlayerDebug') }
	$objects = Join-Path $store 'objects'
	$slots = Join-Path $store 'slots'
	New-Item -ItemType Directory -Force -Path $objects, $slots | Out-Null
	# One publisher at a time across checkouts: a publish that reuses an object
	# must not race another publish's cleanup deleting it.
	$lock = Enter-WaffleStoreLock $store
	try {
	$sizes = [ordered]@{}
	$added = 0
	$now = Get-Date
	$addObject = {
		param([string]$Path, [string]$Hash)
		$target = Join-Path $objects $Hash
		if (-not (Test-Path -LiteralPath $target)) {
			Copy-Item -LiteralPath $Path -Destination "$target.tmp" -Force
			Move-Item -LiteralPath "$target.tmp" -Destination $target -Force
			# Copy-Item keeps the source's time; cleanup measures from now.
			(Get-Item -LiteralPath $target).LastWriteTime = $now
			$script:added++
		}
		$sizes[$Hash] = (Get-Item -LiteralPath $target).Length
	}
	# Not $lane: PowerShell names are case-insensitive, and -Lane has a ValidateSet.
	foreach ($tree in @(@{ Name = 'ui'; Root = $staged.Base }, @{ Name = 'art'; Root = $staged.Art })) {
		foreach ($relative in @($local[$tree.Name].files.Keys)) {
			& $addObject (Join-Path $tree.Root $relative.Replace('/', '\')) $local[$tree.Name].files[$relative]
		}
	}
	$node = (Get-Command node -ErrorAction Stop).Source
	$aapt2 = Join-Path $sdk 'build-tools\35.0.0\aapt2.exe'
	# Each APK is split into pieces the phone can reuse (apk-recipe.mjs).
	$publishApk = {
		param([string]$Path)
		$text = & $node (Join-Path $PSScriptRoot 'apk-recipe.mjs') $Path $objects
		if ($LASTEXITCODE -ne 0) { throw "apk-recipe.mjs failed for $Path" }
		$pieces = $text | ConvertFrom-Json
		foreach ($property in $pieces.objects.PSObject.Properties) {
			if (-not $sizes.Contains($property.Name)) { $script:added++ }
			$sizes[$property.Name] = [long]$property.Value
		}
		$badging = (& $aapt2 dump badging $Path | Select-Object -First 1)
		if ("$badging" -notmatch "versionCode='(\d+)'") { throw "Could not read the versionCode of $Path" }
		$hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $Path).Hash.ToLowerInvariant()
		return [ordered]@{ sha = $hash; size = (Get-Item -LiteralPath $Path).Length; recipe = $pieces.recipe; versionCode = [long]$Matches[1] }
	}
	$devApk = Join-Path $android 'app\build\outputs\apk\dev\debug\app-dev-debug.apk'
	$apkInfo = & $publishApk $devApk
	# The whole dev APK too: dev apps from before v1.1.100 download it instead of a recipe.
	& $addObject $devApk $apkInfo.sha
	$playerInfo = $null
	if (-not $SkipPlayer) {
		$playerInfo = & $publishApk (Join-Path $android 'app\build\outputs\apk\player\debug\app-player-debug.apk')
	}
	$dirty = (& git -C $repo status --porcelain 2>$null | Select-Object -First 1)
	$manifest = [ordered]@{
		format      = 'waffle-dev-slot'
		version     = 1
		slot        = $slotName
		branch      = $branch
		title       = $buildTitle
		note        = $buildNote
		revision    = (Get-GitText @('rev-parse', '--short', 'HEAD')) + $(if ($dirty) { '+dirty' } else { '' })
		dirty       = [bool]$dirty
		appVersion  = (Get-Content -LiteralPath (Join-Path $repo 'package.json') -Raw | ConvertFrom-Json).version
		publishedAt = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
		apk         = $apkInfo
		lanes       = [ordered]@{
			code = [ordered]@{ hash = $local.code.hash }
			ui   = [ordered]@{ hash = $local.ui.hash; files = $local.ui.files }
			art  = [ordered]@{ hash = $local.art.hash; files = $local.art.files }
		}
		sizes       = $sizes
	}
	if ($playerInfo) { $manifest.player = $playerInfo }
	$slotPath = Join-Path $slots "$slotName.json"
	# A phone may be fetching the build this replaces. Restart the hour of grace
	# for its objects, so cleanup keeps them until an hour after the switch.
	if (Test-Path -LiteralPath $slotPath) {
		try {
			foreach ($property in (Get-Content -LiteralPath $slotPath -Raw | ConvertFrom-Json).sizes.PSObject.Properties) {
				if ($sizes.Contains($property.Name)) { continue }
				foreach ($file in @(Get-Item -Path (Join-Path $objects "$($property.Name)*") -ErrorAction SilentlyContinue)) { $file.LastWriteTime = $now }
			}
		} catch { Write-Host "Could not read the previous $slotName manifest: $_" -ForegroundColor Yellow }
	}
	[IO.File]::WriteAllText("$slotPath.tmp", ($manifest | ConvertTo-Json -Depth 8), (New-Object Text.UTF8Encoding $false))
	Move-Item -LiteralPath "$slotPath.tmp" -Destination $slotPath -Force
	$player = if ($playerInfo) { ", player APK $([math]::Round($playerInfo.size / 1MB, 1)) MB" } else { '' }
	Write-Step "published slot '$slotName' ($added new objects, dev APK $([math]::Round($apkInfo.size / 1MB, 1)) MB$player) to $store"

	# Drop objects no slot lists any more, an hour after they were last listed.
	$keep = @{}
	foreach ($file in Get-ChildItem -LiteralPath $slots -Filter '*.json') {
		try { (Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json).sizes.PSObject.Properties | ForEach-Object { $keep[$_.Name] = $true } } catch { }
	}
	$cutoff = (Get-Date).AddHours(-1)
	$freed = 0
	foreach ($file in Get-ChildItem -LiteralPath $objects -File) {
		$hash = $file.Name -replace '\..*$', ''
		if ($keep.ContainsKey($hash) -or $file.LastWriteTime -gt $cutoff) { continue }
		$freed += $file.Length
		Remove-Item -LiteralPath $file.FullName -Force
	}
	if ($freed) { Write-Step "removed $([math]::Round($freed / 1MB, 1)) MB of unused objects" }
	} finally { $lock.Dispose() }
	try {
		$null = Invoke-WebRequest -UseBasicParsing -TimeoutSec 2 -Uri "http://127.0.0.1:$updatePort/health"
		Write-Step 'update server is running; the dev app offers this build when it next comes to the front'
	} catch {
		$serverArgs = if ($PSBoundParameters.ContainsKey('Store') -or $Port -ne 5190) { "-Store `"$store`" -Port $Port" }
			else { '-Install' }
		Write-Host "The update server is not running. Start it with:`n  powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 $serverArgs" -ForegroundColor Yellow
	}
	exit 0
}

if ($Lane -eq 'player') {
	Invoke-Gradle ':app:assemblePlayerDebug'
	$apk = Join-Path $android 'app\build\outputs\apk\player\debug\app-player-debug.apk'
	$version = (Get-Content -LiteralPath (Join-Path $repo 'package.json') -Raw | ConvertFrom-Json).version
	$archive = Join-Path $repo "artifacts\phone\apks\v$version-$($local.code.hash.Substring(0, 7))-$($local.art.hash.Substring(0, 7))-player.apk"
	New-Item -ItemType Directory -Force -Path (Split-Path -Parent $archive) | Out-Null
	Copy-Item -LiteralPath $apk -Destination $archive -Force
	Write-Step "archived $archive"
	Install-Apk $apk
	if (-not $NoLaunch) { Start-App $packages.player }
	Write-Step 'done'
	exit $exitCode
}
$installed = Test-Installed $packages.dev
$record = if ($installed) { Get-DeviceRecord } else { $null }
$remote = @{}
foreach ($name in 'code', 'ui', 'art') {
	$remote[$name] = if ($record -and $record.lanes -and $record.lanes.$name) { $record.lanes.$name } else { $null }
}
$differs = @{}
$stale = @{}
foreach ($name in 'code', 'ui', 'art') {
	$differs[$name] = -not $remote[$name] -or $remote[$name].hash -ne $local[$name].hash
	$stale[$name] = $Force -or $differs[$name]
}
if (-not $installed) { $differs.code = $true; $stale.code = $true }

if ($Lane -eq 'status') {
	Write-Host ("dev app installed: {0}; record: {1}" -f $installed, $(if ($record) { "$($record.branch) $($record.revision) at $($record.deployedAt)" } else { 'none' }))
	foreach ($name in 'code', 'ui', 'art') {
		$there = if ($remote[$name]) { $remote[$name].hash.Substring(0, 7) } else { '-------' }
		Write-Host ("  {0,-4} local {1} phone {2} {3}" -f $name, $local[$name].hash.Substring(0, 7), $there, $(if ($differs[$name]) { 'STALE' } else { 'ok' }))
	}
	exit 0
}

$selected = if ($Lane -eq 'auto') { @('code', 'ui', 'art') | Where-Object { $stale[$_] } } else { @($Lane) | Where-Object { $stale[$_] } }
if ($Lane -ne 'auto' -and $Lane -ne 'code' -and -not $installed) { throw 'The dev app is not installed. Run phone.ps1 without -Lane first.' }
if ($Lane -eq 'code' -and ($differs.ui -or $differs.art)) { Write-Host 'Note: ui/art on the phone are also stale; run without -Lane to sync everything.' -ForegroundColor Yellow }

$lanes = [ordered]@{}
foreach ($name in 'code', 'ui', 'art') { if ($remote[$name]) { $lanes[$name] = $remote[$name] } }
if (-not @($selected).Count) {
	Write-Step 'phone is up to date'
} else {
	Write-Step "deploying: $(@($selected) -join ', ')"
	$now = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
	if ('code' -in $selected) {
		Write-DevConfig $local.code.hash
		Build-DevApk
		Install-Apk (Join-Path $android 'app\build\outputs\apk\dev\debug\app-dev-debug.apk')
		$lanes.code = [ordered]@{ hash = $local.code.hash; at = $now }
	}
	foreach ($name in 'ui', 'art') {
		if ($name -notin $selected) { continue }
		$root = if ($name -eq 'ui') { $staged.Base } else { $staged.Art }
		Sync-Overlay $name $root $local[$name] $remote[$name]
		$lanes[$name] = [ordered]@{ hash = $local[$name].hash; at = $now; files = $local[$name].files }
	}
	Save-DeviceRecord $lanes
}
if (-not $NoLaunch) { Start-App $packages.dev }
Write-Step 'done'
exit $exitCode
