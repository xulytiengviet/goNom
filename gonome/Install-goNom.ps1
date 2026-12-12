param([string]$Target = (Join-Path $env:APPDATA 'NomIME'))
$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath (Join-Path $PSScriptRoot 'lua\gonome-vni.tsv'))) { throw 'Missing generated alias table. Use the CI package.' }
if (!(Test-Path -LiteralPath $Target -PathType Container)) { throw 'Install and initialize NomIME first.' }
$backup=Join-Path $Target ('gonome-backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
$files=@('gonome-telex.schema.yaml','gonome-vni.schema.yaml','hannom-telex.dict.yaml')
$files+=@(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'lua') -File | ForEach-Object { 'lua\'+$_.Name })
foreach($rel in $files){
  $dst=Join-Path $Target $rel
  if(Test-Path -LiteralPath $dst){
    $b=Join-Path $backup $rel
    New-Item -ItemType Directory -Force -Path (Split-Path $b) | Out-Null
    Copy-Item -LiteralPath $dst -Destination $b
  }
  New-Item -ItemType Directory -Force -Path (Split-Path $dst) | Out-Null
  Copy-Item -LiteralPath (Join-Path $PSScriptRoot $rel) -Destination $dst -Force
}
$custom=Join-Path $Target 'default.custom.yaml'
if (!(Test-Path -LiteralPath $custom)) {
  @'
patch:
  schema_list:
    - schema: gonome-telex
    - schema: gonome-vni
'@ | Set-Content -LiteralPath $custom -Encoding UTF8
} else {
  Write-Host 'Keep existing default.custom.yaml. Add gonome-telex and gonome-vni to patch/schema_list manually.'
}
Write-Host 'Open NomIME > Redeploy, then Ctrl+backtick or F4 to choose goNom Telex/VNI.'
Write-Host 'Backups (if overwritten):' $backup
