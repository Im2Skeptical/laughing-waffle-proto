# Shared by the publisher and slot maintenance so restore cannot race GC.
function Enter-WaffleStoreLock([string]$StorePath) {
	$lockPath = Join-Path $StorePath 'publish.lock'
	for ($attempt = 0; ; $attempt++) {
		try { return [IO.File]::Open($lockPath, 'OpenOrCreate', 'ReadWrite', 'None') }
		catch [IO.IOException] {
			if ($attempt -eq 0) { Write-Host 'Waiting for the desktop store lock...' }
			if ($attempt -ge 600) { throw "The desktop store has held $lockPath for 10 minutes." }
			Start-Sleep -Seconds 1
		}
	}
}

function Get-WaffleBuildTitle([string]$Branch) {
	if ($Branch -eq 'main') { return 'Main game' }
	$name = ($Branch -replace '^(?:(?:t3|proto)[/-])+', '' -replace '[-_/]+', ' ').Trim().ToLowerInvariant()
	if (-not $name) { return 'Laughing Waffle' }
	return $name.Substring(0, 1).ToUpperInvariant() + $name.Substring(1)
}
