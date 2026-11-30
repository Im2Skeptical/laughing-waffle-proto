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
  -Status      Show the task, a health check and the published slots.

.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Install
#>
[CmdletBinding(DefaultParameterSetName = 'Run')]
param(
	[Parameter(ParameterSetName = 'Install')][switch]$Install,
	[Parameter(ParameterSetName = 'Remove')][switch]$Remove,
	[Parameter(ParameterSetName = 'Status')][switch]$Status,
	[int]$Port = 5190
)

$ErrorActionPreference = 'Stop'
$store = Join-Path $env:LOCALAPPDATA 'WaffleDev'
$source = Join-Path $PSScriptRoot 'dev-update-server.mjs'
$installed = Join-Path $store 'server\dev-update-server.mjs'
$logPath = Join-Path $store 'server.log'
$taskName = 'Waffle Dev update server'
$node = (Get-Command node -ErrorAction Stop).Source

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

if (-not (Test-Path -LiteralPath (Join-Path $store 'key.txt'))) {
	throw "No key yet. Run phone.ps1 -Lane publish once first; it creates $store."
}

if ($Install) {
	Stop-Installed
	New-Item -ItemType Directory -Force -Path (Split-Path -Parent $installed) | Out-Null
	Copy-Item -LiteralPath $source -Destination $installed -Force
	# conhost --headless keeps the console process without a window.
	$arguments = "--headless `"$node`" `"$installed`" --port $Port --log `"$logPath`""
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

if ($Status) {
	$task = Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
	Write-Host ("task: {0}" -f $(if ($task) { $task.State } else { 'not installed' }))
	Write-Host ("server on port {0}: {1}" -f $Port, $(if (Test-Health) { 'answering' } else { 'not answering' }))
	$key = (Get-Content -LiteralPath (Join-Path $store 'key.txt') -Raw).Trim()
	try {
		$slots = (Invoke-RestMethod -TimeoutSec 3 -Headers @{ 'X-Waffle-Key' = $key } -Uri "http://127.0.0.1:$Port/v1/slots").slots
		foreach ($slot in $slots) { Write-Host ("  {0,-40} {1,-14} v{2,-8} {3}" -f $slot.slot, $slot.revision, $slot.appVersion, $slot.publishedAt) }
	} catch { }
	exit 0
}

& $node $source --port $Port
