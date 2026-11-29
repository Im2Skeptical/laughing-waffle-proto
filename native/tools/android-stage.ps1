param([string]$ToolsRoot = "")

# Stages the Android package inputs under ignored native/build/android-assets:
#   base/  UI layout, styles, font and opening config. Packed into every APK.
#   art/   Shared read-only artwork. Packed only into the full APK; the dev APK
#          reads it from the device overlay that phone.ps1 keeps in sync.
# Unchanged files keep their timestamps so Gradle and phone.ps1 skip them.
$ErrorActionPreference = "Stop"
$native = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $native
$tools = if ($ToolsRoot) { [IO.Path]::GetFullPath($ToolsRoot) } else { Join-Path $native ".tools" }
$stage = Join-Path $native "build\android-assets"
$base = Join-Path $stage "base"
$artStage = Join-Path $stage "art"

# Relative destination path => absolute source path.
$baseFiles = [ordered]@{}
foreach ($name in @("connected.rml", "interaction.rcss", "connected-layout.rcss", "connected-settlement.rcss")) {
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

# The connected app builds its card atlas from these read-only sprite sheets.
$artPaths = foreach ($sheet in @("full-map-content-prototype", "settlement-pieces-0", "settlement-pieces-1", "settlement-pieces-2", "resource-language")) {
	foreach ($extension in @("json", "png")) { "images/sprite-sheets/$sheet.$extension" }
}
$artPaths += @(
	"images/dark-fantasy/vassal-class-v1/scholar-founder.png",
	"images/dark-fantasy/vassal-class-v1/warrior-founder.png"
)
$artPaths += Get-ChildItem -LiteralPath (Join-Path $repo "images/dark-fantasy/heirlooms-v1") -File -Filter "*.png" |
	Sort-Object Name | ForEach-Object { "images/dark-fantasy/heirlooms-v1/$($_.Name)" }
$mapArtRoot = "images/dark-fantasy/map-generation-prototype/assets/runtime"
$artPaths += "cloud-banks-v2", "cloud-banks-v3", "cloud-cumulus-v1" | ForEach-Object {
	"images/dark-fantasy/map-generation-prototype/$_.png"
}
$artPaths += foreach ($atlas in @("terrain-kit-v1", "monster-ground-v1", "relief-v1", "settlement-buildings-v1", "crown-modular-v1", "landmarks-v1")) {
	foreach ($extension in @("json", "webp")) { "$mapArtRoot/$atlas.$extension" }
}
$artPaths += "$mapArtRoot/bank-profiles-v1.webp"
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
