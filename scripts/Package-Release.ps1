<#
.SYNOPSIS
Packages the already-built Release x64 plug-in into a ZIP for a GitHub release.

.DESCRIPTION
Does not build anything and does not need the Photoshop SDK. Build
BLP2-Format-PS.sln as Release | x64 first, then run this script. The ZIP contains
the plug-in, INSTALL.txt, RELEASE-NOTES.txt (taken from the matching CHANGELOG.md
section) and LICENSE. A .sha256 file is written next to the ZIP.

.EXAMPLE
.\scripts\Package-Release.ps1 -Version 1.0.0
#>
[CmdletBinding()]
param(
	[Parameter(Mandatory = $true)]
	[ValidatePattern('^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.-]+)?$')]
	[string]$Version,

	[string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $OutputDirectory) { $OutputDirectory = Join-Path $root 'dist' }

$plugin = Join-Path $root 'build\x64\Release\Blp2-format-ps.8bi'
$installTemplate = Join-Path $root 'packaging\INSTALL.txt'
$license = Join-Path $root 'LICENSE'
$changelog = Join-Path $root 'CHANGELOG.md'
foreach ($required in $plugin, $installTemplate, $license, $changelog) {
	if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
		throw "Required file not found: $required (build Release | x64 first for the plug-in)."
	}
}

# Extract this version's section from CHANGELOG.md
$notes = New-Object System.Collections.Generic.List[string]
$inSection = $false
$heading = '^##\s+\[?v?' + [regex]::Escape($Version) + '\]?(\s|$)'
foreach ($line in Get-Content -LiteralPath $changelog) {
	if ($line -match $heading) { $inSection = $true; $notes.Add($line); continue }
	if ($inSection -and $line -match '^##\s') { break }
	if ($inSection) { $notes.Add($line) }
}
if (-not $inSection) {
	throw "CHANGELOG.md has no '## [$Version]' section. Add one before packaging."
}

$commit = $null
$dirty = $false
if (Get-Command git -ErrorAction SilentlyContinue) {
	$commit = (& git -C $root rev-parse --short HEAD 2>$null)
	if ($LASTEXITCODE -ne 0) { $commit = $null }
	$dirty = [bool](& git -C $root status --porcelain -- src tests/Blp2CodecTests tests/Blp2-format-psTests 2>$null)
}
if ($dirty) {
	Write-Warning 'There are uncommitted changes under src or tests; the package may not match a tagged commit.'
}

$sources = Get-ChildItem -LiteralPath (Join-Path $root 'src') -Recurse -File -Include *.cpp, *.h, *.hpp, *.rc, *.json, *.vcxproj
$newestSource = $sources | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if ($newestSource -and $newestSource.LastWriteTime -gt (Get-Item -LiteralPath $plugin).LastWriteTime) {
	Write-Warning "Plug-in is older than $($newestSource.FullName). Rebuild Release | x64 before releasing."
}

$name = "BLP2-Format-Plugin-v$Version-Windows-x64"
$package = Join-Path $OutputDirectory "$name.zip"
$staging = Join-Path $OutputDirectory $name
if ((Test-Path -LiteralPath $package) -or (Test-Path -LiteralPath $staging)) {
	throw "Output already exists for $name in $OutputDirectory. Delete it or bump the version."
}

New-Item -ItemType Directory -Path $staging -Force | Out-Null
try {
	Copy-Item -LiteralPath $plugin -Destination $staging
	Copy-Item -LiteralPath $license -Destination $staging

	$install = (Get-Content -LiteralPath $installTemplate -Raw).Replace('{{VERSION}}', $Version)
	Set-Content -LiteralPath (Join-Path $staging 'INSTALL.txt') -Value $install -Encoding UTF8

	$header = @("BLP2 Format Plug-in for Adobe Photoshop $Version", "Built: $(Get-Date -Format 'yyyy-MM-dd')")
	if ($commit) { $header += "Commit: $commit" }
	Set-Content -LiteralPath (Join-Path $staging 'RELEASE-NOTES.txt') -Value ($header + '' + $notes) -Encoding UTF8

	Compress-Archive -LiteralPath $staging -DestinationPath $package
} finally {
	Remove-Item -LiteralPath $staging -Recurse -Force -ErrorAction SilentlyContinue
}

$hash = (Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -LiteralPath "$package.sha256" -Value "$hash  $name.zip" -Encoding ASCII

Write-Output "Package : $package"
Write-Output "SHA-256 : $hash"
Write-Output ''
Write-Output "Next: git tag v$Version; git push origin v$Version, then create the GitHub release for that tag,"
Write-Output 'attach the ZIP (and .sha256), and paste the notes below.'
Write-Output ''
$notes | ForEach-Object { Write-Output $_ }
