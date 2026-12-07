# Make the stock Vartok projectile sphere transparent to the LaserPointer trace.
#Requires -Version 7.4
param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Destination,
    [Parameter(Mandatory)][string]$UAssetApiDll
)

$ErrorActionPreference = 'Stop'
Add-Type -Path $UAssetApiDll
$engine = [UAssetAPI.UnrealTypes.EngineVersion]::VER_UE4_27
# Use the game's configured trace and response names in the serialized table.
$laserChannel = 'LaserPointer'
$ignore = 'ECR_Ignore'
# A named UE collision preset replaces the response table on package load.
$customProfile = 'Custom'
$queryOnly = 'ECollisionEnabled::QueryOnly'

# Find a tagged field by its Unreal name.
function Find-Property($Properties, [string]$PropertyName) {
    $Properties | Where-Object { $_.Name.ToString() -ceq $PropertyName } | Select-Object -First 1
}

# Locate the original sphere's body instance.
function Get-SphereBody($Asset) {
    $sphere = $Asset.Exports | Where-Object { $_.ObjectName.ToString() -ceq 'SphereComponent' }
    return Find-Property $sphere.Data 'BodyInstance'
}

# Read the explicit overrides from the sphere's collision table.
function Get-SphereResponses($Body) {
    $collision = Find-Property $Body.Value 'CollisionResponses'
    $entries = Find-Property $collision.Value 'ResponseArray'
    if (!$entries) { throw 'The stock Vartok sphere has no serialized response array.' }
    return $entries
}

$asset = [UAssetAPI.UAsset]::new($Source, $engine)
$body = Get-SphereBody $asset
$profile = Find-Property $body.Value 'CollisionProfileName'
$enabled = Find-Property $body.Value 'CollisionEnabled'
if ($profile.Value.ToString() -ceq 'Projectile') {
    # Keep the stock profile's query-only mode and per-channel overrides in the local sphere.
    $profile.Value = [UAssetAPI.UnrealTypes.FName]::new($asset, $customProfile, 0)
    if (!$enabled) {
        $enabled = [UAssetAPI.PropertyTypes.Objects.BytePropertyData]::new(
            [UAssetAPI.UnrealTypes.FName]::new($asset, 'CollisionEnabled', 0))
        $enabled.ByteType = [UAssetAPI.PropertyTypes.Objects.BytePropertyType]::FName
        $enabled.EnumType = [UAssetAPI.UnrealTypes.FName]::new($asset, 'ECollisionEnabled', 0)
        $body.Value.Insert(1, $enabled)
    }
    $enabled.EnumValue = [UAssetAPI.UnrealTypes.FName]::new($asset, $queryOnly, 0)
} elseif ($profile.Value.ToString() -cne $customProfile -or $enabled.EnumValue.ToString() -cne $queryOnly) {
    throw 'Unexpected collision profile on the stock Vartok sphere.'
}
$entries = Get-SphereResponses $body
$row = $entries.Value | Where-Object {
    (Find-Property $_.Value 'Channel').Value.ToString() -ceq $laserChannel
} | Select-Object -First 1
if (!$row) {
    $template = $entries.Value[0]
    $channelTag = Find-Property $template.Value 'Channel'
    $responseTag = Find-Property $template.Value 'Response'
    $row = [UAssetAPI.PropertyTypes.Structs.StructPropertyData]::new($template.Name, $template.StructType)
    $channel = [UAssetAPI.PropertyTypes.Objects.NamePropertyData]::new($channelTag.Name)
    $channel.Value = [UAssetAPI.UnrealTypes.FName]::new($asset, $laserChannel, 0)
    $response = [UAssetAPI.PropertyTypes.Objects.BytePropertyData]::new($responseTag.Name)
    $response.ByteType = $responseTag.ByteType
    $response.EnumType = $responseTag.EnumType
    $row.Value.Add($channel)
    $row.Value.Add($response)
    $entries.Value = @($entries.Value) + $row
}
(Find-Property $row.Value 'Response').EnumValue = [UAssetAPI.UnrealTypes.FName]::new($asset, $ignore, 0)
$null = New-Item -ItemType Directory -Path (Split-Path $Destination -Parent) -Force
$asset.Write($Destination)

# Check that the response survives writing the cooked package pair.
$readback = [UAssetAPI.UAsset]::new($Destination, $engine)
$verifiedBody = Get-SphereBody $readback
$laser = (Get-SphereResponses $verifiedBody).Value | Where-Object {
    (Find-Property $_.Value 'Channel').Value.ToString() -ceq $laserChannel
}
if (@($laser).Count -ne 1 -or (Find-Property $laser.Value 'Response').EnumValue.ToString() -cne $ignore) {
    throw 'The cooked sphere did not retain the LaserPointer response.'
}
if ((Find-Property $verifiedBody.Value 'CollisionProfileName').Value.ToString() -cne $customProfile -or
    (Find-Property $verifiedBody.Value 'CollisionEnabled').EnumValue.ToString() -cne $queryOnly) {
    throw 'The cooked sphere did not retain the custom query-only profile.'
}
