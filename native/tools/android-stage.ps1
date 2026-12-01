param([string]$ToolsRoot = "")

# Stages the Android package inputs under ignored native/build/android-assets:
#   base/  UI layout, styles, font and opening config.
#   art/   Shared read-only artwork.
# Both go into the player and dev APKs. The dev app also reads them from a
# device overlay, so phone.ps1 and the in-app updater can replace them without
# a new APK.
# Unchanged files keep their timestamps so Gradle and phone.ps1 skip them.
$ErrorActionPreference = "Stop"
$native = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $native
$tools = if ($ToolsRoot) { [IO.Path]::GetFullPath($ToolsRoot) } else { Join-Path $native ".tools" }
$stage = Join-Path $native "build\android-assets"
$base = Join-Path $stage "base"
$artStage = Join-Path $stage "art"

# Relative destination path => absolute source path. The UI and art lists are
# the inventories the Windows package also uses (assets/game-ui.txt and
# assets/browser-art.txt).
function Read-List([string]$Path) {
	return @(Get-Content -LiteralPath $Path | ForEach-Object { $_.Trim() } | Where-Object { $_ })
}
$baseFiles = [ordered]@{}
foreach ($name in Read-List (Join-Path $native "assets\game-ui.txt")) {
	$baseFiles["ui/$name"] = Join-Path $native "assets\ui\$name"
}
$baseFiles["game/opening.json"] = Join-Path $native "reference\fixtures\seed-1\state-0.json"

$fontDir = Join-Path $tools "src\RmlUi-6.3-font"
$font = Join-Path $fontDir "RmlUi-6.3\Samples\assets\LatoLatin-Regular.ttf"
$fontLicense = Join-Path $fontDir "RmlUi-6.3\Samples\assets\LICENSE.txt"
if (-not (Test-Path -LiteralPath $font) -or -not (Test-Path -LiteralPath $fontLicense)) {
	$rmlTar = Join-Path $tools "cache\RmlUi-6.3.tar.gz"
	if (-not (Test-Path -LiteralPath $rmlTar)) { throw "Missing $rmlTar. Run native/tools/bootstrap-android.ps1 first." }
	New-Item -ItemType Directory -Force -Path $fontDir | Out-Null
	& tar.exe -xzf $rmlTar -C $fontDir "RmlUi-6.3/Samples/assets/LatoLatin-Regular.ttf" "RmlUi-6.3/Samples/assets/LICENSE.txt"
	if ($LASTEXITCODE -ne 0) { throw "font extract failed" }
}
$baseFiles["ui/LatoLatin-Regular.ttf"] = $font
$baseFiles["ui/FONT-LICENSE.txt"] = $fontLicense

$artPaths = Read-List (Join-Path $native "assets\browser-art.txt")
$artFiles = [ordered]@{}
foreach ($art in $artPaths) { $artFiles[$art] = Join-Path $repo $art }

function Sync-Stage([string]$Root, $Files) {
	New-Item -ItemType Directory -Force -Path $Root | Out-Null
	foreach ($relative in $Files.Keys) {
		$source = Get-Item -LiteralPath $Files[$relative]
		if ($source.Length -lt 32) { throw "asset too small: $($source.FullName)" }
		$destination = Join-Path $Root $relative
		$existing = Get-Item -LiteralPath $destination -ErrorAction SilentlyContinue
		if ($existing -and $existing.Length -eq $source.Length -and $existing.LastWriteTimeUtc -eq $source.LastWriteTimeUtc) { continue }
		New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
		Copy-Item -LiteralPath $source.FullName -Destination $destination -Force
	}
	$prefix = [IO.Path]::GetFullPath($Root).TrimEnd('\') + '\'
	Get-ChildItem -LiteralPath $Root -Recurse -File | ForEach-Object {
		$relative = $_.FullName.Substring($prefix.Length).Replace('\', '/')
		if (-not $Files.Contains($relative)) { Remove-Item -LiteralPath $_.FullName -Force }
	}
}

Sync-Stage $base $baseFiles
Sync-Stage $artStage $artFiles
[pscustomobject]@{ Base = $base; Art = $artStage; BaseFiles = @($baseFiles.Keys); ArtFiles = @($artFiles.Keys) }
