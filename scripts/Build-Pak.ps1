# Author, cook, and package the client Blueprint with Unreal Engine 4.27.2.
#Requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games\UE_4.27'),
    [string]$BuildRoot = 'D:\DRGModBuild\ScalebrambleGroupPing',
    [string]$StockPak,
    [string]$UAssetApiDll,
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version = '1.0.1'
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$root = Split-Path $PSScriptRoot -Parent
$moduleName = 'ScalebrambleGroupPing'
$source = Join-Path $root 'engine/FSD'
$workspace = Join-Path $BuildRoot 'FSD'
$project = Join-Path $workspace 'FSD.uproject'
$run = Join-Path $BuildRoot ('evidence-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$tools = Join-Path $EngineRoot 'Engine'
$editor = Join-Path $tools 'Binaries/Win64/UE4Editor-Cmd.exe'
$unrealPak = Join-Path $tools 'Binaries/Win64/UnrealPak.exe'
$dist = Join-Path $root 'dist'
# Stock projectile whose collision sphere can intercept the laser beam.
$projectilePackage = 'Content/Enemies/TentaclePlant/PRJ_TentaclePlant_New'
$null = New-Item -ItemType Directory -Path $workspace,$run,$dist -Force
Copy-Item -LiteralPath (Join-Path $source 'FSD.uproject'),(Join-Path $source 'Source') -Destination $workspace -Recurse -Force
${env:UE-LocalDataCachePath} = Join-Path $BuildRoot 'DerivedDataCache'
Write-Host "Build evidence: $run"

# Preserve tool output for diagnosis and stop immediately on a failed build stage.
function Invoke-BuildStage([string]$ToolPath, [string]$Stage, [string[]]$ToolArguments) {
    $log = Join-Path $run "$Stage.log"
    & $ToolPath @ToolArguments *> $log
    if ($LASTEXITCODE -ne 0) {
        Get-Content -LiteralPath $log -Tail 35 | Write-Host
        throw "$Stage failed. See $log"
    }
}

# Resolve the local DRG install without assuming its Steam library drive.
if (!$StockPak) {
    foreach ($registryRoot in 'HKLM:/SOFTWARE','HKLM:/SOFTWARE/WOW6432Node') {
        $gameKey = Join-Path $registryRoot 'Microsoft/Windows/CurrentVersion/Uninstall/Steam App 548430'
        $install = Get-ItemPropertyValue -LiteralPath $gameKey -Name InstallLocation -ErrorAction SilentlyContinue
        if ($install) { $StockPak = Join-Path $install 'FSD/Content/Paks/FSD-WindowsNoEditor.pak'; break }
    }
}
if (!$StockPak -or !(Test-Path -LiteralPath $StockPak -PathType Leaf)) { throw 'Pass the installed FSD Pak with -StockPak.' }
$StockPak = (Resolve-Path -LiteralPath $StockPak).Path
if (!$UAssetApiDll) {
    # Match the UAssetAPI release used for the UE 4.27 native projectile package.
    $apiVersion = '1.1.0'
    $apiFolder = Join-Path $BuildRoot "Dependencies/UAssetAPI-$apiVersion"
    $UAssetApiDll = Join-Path $apiFolder 'UAssetAPI.dll'
    if (!(Test-Path -LiteralPath $UAssetApiDll -PathType Leaf)) {
        $apiZip = Join-Path $run "UAssetAPI-v$apiVersion.zip"
        Invoke-WebRequest "https://github.com/atenfyr/UAssetAPI/releases/download/v$apiVersion/UAssetAPI-v$apiVersion.zip" `
            -OutFile $apiZip -TimeoutSec 60
        Expand-Archive -LiteralPath $apiZip -DestinationPath $apiFolder -Force
    }
}
$UAssetApiDll = (Resolve-Path -LiteralPath $UAssetApiDll).Path

Invoke-BuildStage (Join-Path $tools 'Build/BatchFiles/Build.bat') 'compile' @('FSDEditor','Win64','Development',
    "-Project=$project",'-WaitMutex','-NoHotReloadFromIDE')
$common = @($project,'-unattended','-nullrhi','-nosplash','-nosound','-nocrashreports')
Invoke-BuildStage $editor 'author' ($common + @('-run=GroupPingAuthor',"-abslog=$run/author-editor.log"))
if (!(Select-String -LiteralPath "$run/author-editor.log" -SimpleMatch 'GROUP_PING_GENERATED' -Quiet)) {
    throw "The authoring commandlet did not save InitCave. See $run/author-editor.log"
}

$cooked = Join-Path $run 'Cooked'
Invoke-BuildStage $editor 'cook' ($common + @('-run=Cook','-TargetPlatform=WindowsNoEditor','-NoDefaultMaps',
    '-NoGameAlwaysCook','-unversioned',"-CookDir=$workspace/Content/$moduleName", "-OutputDir=$cooked", "-abslog=$run/cook-editor.log"))
$cookedRoot = Join-Path $cooked 'FSD'
$registry = Join-Path $run 'AssetRegistry.bin'
Invoke-BuildStage $editor 'registry' ($common + @('-DDC=NoShared','-run=GroupPingAuthor',"-RegistryInput=$cookedRoot/AssetRegistry.bin",
    "-RegistryOutput=$registry","-abslog=$run/registry-editor.log"))

# Fix the trace on the asset that owns the blocking shape before mounting it.
$stock = Join-Path $run 'Stock'
$patched = Join-Path $run 'Patched'
Invoke-BuildStage $unrealPak 'extract-projectile' @($StockPak,'-Extract',$stock,"-Filter=FSD/$projectilePackage.*",'-abslog=NUL')
& (Join-Path $PSScriptRoot 'Set-VartokLaserResponse.ps1') -Source "$stock/FSD/$projectilePackage.uasset" `
    -Destination "$patched/$projectilePackage.uasset" -UAssetApiDll $UAssetApiDll

# Stage the client Blueprint and the two files of the modified stock projectile.
$files = [ordered]@{'AssetRegistry.bin' = $registry}
foreach ($extension in 'uasset','uexp') {
    $relative = "Content/$moduleName/InitCave.$extension"
    $files[$relative] = Join-Path $cookedRoot $relative
    $files["$projectilePackage.$extension"] = Join-Path $patched "$projectilePackage.$extension"
}
$response = Join-Path $run 'pack.txt'
$files.GetEnumerator() | ForEach-Object {
    if (!(Test-Path -LiteralPath $_.Value -PathType Leaf)) { throw "Missing $($_.Value)" }
    '"{0}" "../../../FSD/{1}"' -f $_.Value, $_.Key
} | Set-Content -LiteralPath $response -Encoding utf8NoBOM
$pak = Join-Path $run "${moduleName}_P.pak"
Invoke-BuildStage $unrealPak 'pack' @($pak,"-Create=$response",'-abslog=NUL')
Invoke-BuildStage $unrealPak 'verify' @($pak,'-Verify','-abslog=NUL')
Invoke-BuildStage $unrealPak 'list' @($pak,'-List','-abslog=NUL')
$list = Get-Content -LiteralPath "$run/list.log" -Raw
$entries = [regex]::Matches($list, '"([^"\r\n]+)" offset: \d+, size: \d+ bytes') | ForEach-Object { $_.Groups[1].Value }
if ($list -notmatch '(?m)\bMount point \.\./\.\./\.\./FSD/\r?$' -or
    (Compare-Object @($files.Keys) @($entries) -CaseSensitive) -or
    !(Select-String -LiteralPath "$run/verify.log" -SimpleMatch "healthy, $($files.Count) files checked." -Quiet)) {
    throw "Unexpected Pak mount, contents or integrity. See $run."
}

# Create a single ZIP with the Pak at root and verify the archived payload hashes.
$zipName = "$moduleName-v$Version.zip"
$zip = Join-Path $run $zipName
$payloads = [ordered]@{"${moduleName}_P.pak" = $pak; 'LICENSES.txt' = (Join-Path $root 'LICENSE')}
$archive = [IO.Compression.ZipFile]::Open($zip, 'Create')
try {
    foreach ($entry in $payloads.GetEnumerator()) {
        $null = [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $entry.Value, $entry.Key)
    }
} finally { $archive.Dispose() }
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    if (Compare-Object @($payloads.Keys) @($archive.Entries.FullName) -CaseSensitive) { throw 'Unexpected ZIP entries.' }
    foreach ($entry in $archive.Entries) {
        $stream = $entry.Open()
        try {
            if ((Get-FileHash -InputStream $stream).Hash -cne (Get-FileHash -LiteralPath $payloads[$entry.FullName]).Hash) {
                throw "Invalid ZIP payload: $($entry.FullName)"
            }
        } finally { $stream.Dispose() }
    }
} finally { $archive.Dispose() }
$release = Join-Path $dist $zipName
Copy-Item -LiteralPath $zip -Destination $release -Force
Get-FileHash -LiteralPath $release,$pak -Algorithm SHA256
