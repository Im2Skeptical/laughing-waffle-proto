<#
.SYNOPSIS
Runs or installs the desktop server that Waffle Dev pulls builds from.

.DESCRIPTION
Publish a build with `phone.ps1 -Lane publish`; this server hands it to the
Waffle Dev app over Tailscale or the LAN on port 5190. Requests need the key
in %LOCALAPPDATA%\WaffleDev\key.txt, which dev APKs carry.

  (no switch)  Run in this window until Ctrl+C.
  -Install     Copy the server into the store and register a per-user logon
               task, "Waffle Dev update server", then start it. No window.
  -Remove      Stop and unregister the task. The store and its builds stay.
  -Status      Show the task, a health check and the active and retired slots.
  -Retire      Hide a published slot by moving its manifest to retired-slots/.
  -Restore     Reactivate a retired slot if its published objects still exist.

.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Install
#>
[CmdletBinding(DefaultParameterSetName = 'Run')]
param(
	[Parameter(ParameterSetName = 'Install')][switch]$Install,
	[Parameter(ParameterSetName = 'Remove')][switch]$Remove,
	[Parameter(ParameterSetName = 'Status')][switch]$Status,
	[Parameter(Mandatory, ParameterSetName = 'Retire')]
	[ValidatePattern('^[A-Za-z0-9._-]{1,120}$')][string]$Retire,
	[Parameter(Mandatory, ParameterSetName = 'Restore')]
	[ValidatePattern('^[A-Za-z0-9._-]{1,120}$')][string]$Restore,
	[string]$Store = (Join-Path $env:LOCALAPPDATA 'WaffleDev'),
	[ValidateRange(1, 65535)][int]$Port = 5190
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'dev-update-store.ps1')
$store = [IO.Path]::GetFullPath($Store)
$source = Join-Path $PSScriptRoot 'dev-update-server.mjs'
$installed = Join-Path $store 'server\dev-update-server.mjs'
$logPath = Join-Path $store 'server.log'
$taskName = if ($store -eq (Join-Path $env:LOCALAPPDATA 'WaffleDev')) { 'Waffle Dev update server' }
	else { "Waffle Dev update server (port $Port)" }
$activeSlots = Join-Path $store 'slots'
$retiredSlots = Join-Path $store 'retired-slots'

function Test-Health {
	try {
		$null = Invoke-WebRequest -UseBasicParsing -TimeoutSec 2 -Uri "http://127.0.0.1:$Port/health"
		return $true
	} catch { return $false }
}

function Stop-Installed {
	$task = Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
	if ($task) { Stop-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue }
	Get-CimInstance Win32_Process -Filter "Name = 'node.exe'" |
		Where-Object { $_.CommandLine -and $_.CommandLine.Contains($installed) } |
		ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
}

function Show-Slots([string]$Heading, [string]$Directory) {
	Write-Host $Heading
	$files = @(Get-ChildItem -LiteralPath $Directory -Filter '*.json' -File -ErrorAction SilentlyContinue)
	if (-not $files.Count) { Write-Host '  (none)' }
	foreach ($file in $files) {
		try {
			$slot = Get-Content -LiteralPath $file.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
			$title = if ($slot.title) { $slot.title } else { Get-WaffleBuildTitle $slot.branch }
			Write-Host ("  {0} [{1}]  {2}  v{3}  {4}" -f $title, $file.BaseName, $slot.revision, $slot.appVersion, $slot.publishedAt)
		} catch { Write-Warning "Could not read $($file.Name): $_" }
	}
}

if ($Status) {
	$task = Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
	Write-Host ("task: {0}" -f $(if ($task) { $task.State } else { 'not installed' }))
	Write-Host ("server on port {0}: {1}" -f $Port, $(if (Test-Health) { 'answering' } else { 'not answering' }))
	Show-Slots 'Published slots' $activeSlots
	Show-Slots 'Retired slots' $retiredSlots
	exit 0
}

if ($Retire -or $Restore) {
	if (-not (Test-Path -LiteralPath $store -PathType Container)) { throw "No desktop store at $store." }
	$lock = Enter-WaffleStoreLock $store
	try {
		$name = if ($Restore) { $Restore } else { $Retire }
		$from = if ($Restore) { $retiredSlots } else { $activeSlots }
		$to = if ($Restore) { $activeSlots } else { $retiredSlots }
		$manifest = Join-Path $from "$name.json"
		$destination = Join-Path $to "$name.json"
		if (-not (Test-Path -LiteralPath $manifest -PathType Leaf)) { throw "No slot '$name' in $from." }
		if (Test-Path -LiteralPath $destination) { throw "Slot '$name' already exists in $to." }
		if ($Restore) {
			$slot = Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json
			$objects = Join-Path $store 'objects'
			# sizes contains every required object, including recipe pieces. A
			# player's full APK SHA is for verification and may not be stored.
			$hashes = if ($null -ne $slot.sizes) { @($slot.sizes.PSObject.Properties.Name) }
			if (-not $hashes) { throw "Slot '$name' has no object list. Please republish from the branch." }
			foreach ($hash in $hashes) {
				if ($hash -cnotmatch '^[a-f0-9]{64}$' -or -not (Test-Path -LiteralPath (Join-Path $objects $hash) -PathType Leaf)) {
					throw "Slot '$name' has missing or invalid objects. Please republish from the branch."
				}
			}
		}
		New-Item -ItemType Directory -Force -Path $to | Out-Null
		[IO.File]::Move($manifest, $destination)
		$action = if ($Restore) { 'Restored' } else { 'Retired' }
		Write-Host "$action slot '$name'."
	} finally { $lock.Dispose() }
	exit 0
}

if (-not $Remove -and -not (Test-Path -LiteralPath (Join-Path $store 'key.txt'))) {
	throw "No key yet. Run phone.ps1 -Lane publish once first; it creates $store."
}

if ($Install) {
	$node = (Get-Command node -ErrorAction Stop).Source
	Stop-Installed
	New-Item -ItemType Directory -Force -Path (Split-Path -Parent $installed) | Out-Null
	Copy-Item -LiteralPath $source -Destination $installed -Force
	# conhost --headless keeps the console process without a window.
	$arguments = "--headless `"$node`" `"$installed`" --store `"$store`" --port $Port --log `"$logPath`""
	$action = New-ScheduledTaskAction -Execute "$env:SystemRoot\System32\conhost.exe" -Argument $arguments -WorkingDirectory $store
	$trigger = New-ScheduledTaskTrigger -AtLogOn -User "$env:USERDOMAIN\$env:USERNAME"
	$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries `
		-ExecutionTimeLimit ([TimeSpan]::Zero) -RestartCount 5 -RestartInterval (New-TimeSpan -Minutes 1) -MultipleInstances IgnoreNew
	$principal = New-ScheduledTaskPrincipal -UserId "$env:USERDOMAIN\$env:USERNAME" -LogonType Interactive -RunLevel Limited
	Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -Settings $settings -Principal $principal `
		-Description 'Serves phone.ps1 -Lane publish builds to the Waffle Dev app (native/tools/dev-update-server.ps1).' -Force | Out-Null
	Start-ScheduledTask -TaskName $taskName
	$deadline = (Get-Date).AddSeconds(10)
	while (-not (Test-Health) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 300 }
	if (-not (Test-Health)) { throw "The task started but the server does not answer on port $Port. See $logPath." }
	Write-Host "Installed '$taskName'. It starts at logon and serves $store on port $Port. Log: $logPath"
	exit 0
}

if ($Remove) {
	Stop-Installed
	if (Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue) {
		Unregister-ScheduledTask -TaskName $taskName -Confirm:$false
	}
	Write-Host "Removed '$taskName'. Published builds remain in $store."
	exit 0
}

$node = (Get-Command node -ErrorAction Stop).Source
& $node $source --store $store --port $Port
exit $LASTEXITCODE
