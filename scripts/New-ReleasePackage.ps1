[CmdletBinding()]
param(
	[Parameter(Mandatory = $true)]
	[string]$OutputDirectory,

	[Parameter(Mandatory = $true)]
	[string]$PhotoshopSDKRoot
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$sdkHeader = Join-Path $PhotoshopSDKRoot 'pluginsdk\photoshopapi\photoshop\PIFormat.h'
if (-not (Test-Path -LiteralPath $sdkHeader -PathType Leaf)) {
	throw "PhotoshopSDKRoot must contain pluginsdk\photoshopapi\photoshop\PIFormat.h: $PhotoshopSDKRoot"
}
$PhotoshopSDKRoot = (Resolve-Path -LiteralPath $PhotoshopSDKRoot).Path

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
	throw 'Visual Studio Installer vswhere.exe was not found.'
}
$msbuild = & $vswhere -latest -products '*' -version '[18.0,19.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if ($LASTEXITCODE -ne 0 -or -not $msbuild) {
	throw 'Visual Studio 2026 with MSBuild and the C++ x64 tools was not found.'
}

$package = Join-Path $OutputDirectory 'BLP2-Photoshop-Windows-x64.zip'
$staging = Join-Path $OutputDirectory 'package'
if ((Test-Path -LiteralPath $package) -or (Test-Path -LiteralPath $staging)) {
	throw "Package output already exists in $OutputDirectory; use an empty output directory."
}

Push-Location $root
try {
	& $msbuild 'Blp2Photoshop.sln' /t:Rebuild /p:Configuration=Release /p:Platform=x64 "/p:PhotoshopSDKRoot=$PhotoshopSDKRoot" /m /nologo
	if ($LASTEXITCODE -ne 0) { throw 'Release solution build failed.' }

	& '.\build\x64\Release\Blp2CodecTests.exe'
	if ($LASTEXITCODE -ne 0) { throw 'Codec tests failed.' }

	& $msbuild 'tests\Blp2PhotoshopTests\Blp2PhotoshopTests.vcxproj' /t:Rebuild,RunProtocolTests /p:Configuration=Release /p:Platform=x64 "/p:PhotoshopSDKRoot=$PhotoshopSDKRoot" /m /nologo
	if ($LASTEXITCODE -ne 0) { throw 'Photoshop host protocol tests failed.' }

	New-Item -ItemType Directory -Path $staging -Force | Out-Null
	Copy-Item -LiteralPath '.\build\x64\Release\Blp2Photoshop.8bi', '.\README.md', '.\LICENSE' -Destination $staging
	Compress-Archive -LiteralPath (Join-Path $staging 'Blp2Photoshop.8bi'), (Join-Path $staging 'README.md'), (Join-Path $staging 'LICENSE') -DestinationPath $package
	Write-Output "Release package: $package"
} finally {
	Pop-Location
}
