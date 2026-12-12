# Developer-side verification only. Never included in downloadable EXE.
param(
 [Parameter(Mandatory=$true)][string]$Evidence,
 [Parameter(Mandatory=$true)][string]$Win32,
 [Parameter(Mandatory=$true)][string]$Win64,
 [Parameter(Mandatory=$true)][string]$ExpectedPublisherThumbprint
)
$ErrorActionPreference='Stop'
function Require([bool]$ok,[string]$why){if(!$ok){throw $why}}
$e=Get-Content -LiteralPath $Evidence -Raw | ConvertFrom-Json
Require ($e.schema -eq 'gonome-acceptance-v1') 'Evidence schema mismatch'
Require ($e.commit -match '^[0-9a-f]{40}$') 'Missing source commit'
Require (![string]::IsNullOrWhiteSpace($e.reviewer)) 'Missing accountable reviewer'
Require ($e.reviewed -eq $true) 'Human independent review missing'
$thumb=$ExpectedPublisherThumbprint.Replace(' ','').ToUpperInvariant()
Require ($thumb -match '^[A-F0-9]{40}$') 'Expected publisher certificate thumbprint missing'
foreach($item in @(@{Arch='x86';File=$Win32;Machine=332},@{Arch='x64';File=$Win64;Machine=34404})){
 $arch=$item.Arch;$path=(Resolve-Path -LiteralPath $item.File).Path
 $rows=@($e.binaries|Where-Object {$_.arch -eq $arch})
 Require ($rows.Count -eq 1) "Missing or duplicate evidence: $arch"
 $row=$rows[0]
 $hash=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
 Require ($hash -eq $row.sha256) "Evidence not bound to binary: $arch"
 $sig=Get-AuthenticodeSignature -LiteralPath $path
 Require ($sig.Status -eq 'Valid') "Authenticode invalid: $arch"
 Require ($null -ne $sig.TimeStamperCertificate) "No timestamp: $arch"
 Require ($sig.SignerCertificate.Thumbprint.ToUpperInvariant() -eq $thumb) "Unexpected publisher: $arch"
 $bytes=[IO.File]::ReadAllBytes($path);$off=[BitConverter]::ToInt32($bytes,60)
 Require ([BitConverter]::ToUInt16($bytes,$off+4) -eq $item.Machine) "PE architecture wrong: $arch"
 Require ($row.unsigned_to_signed_code_verified -eq $true) "Signed code equivalence unreviewed: $arch"
 Require ($row.browser_review -eq 'PASS') "Browser warning unresolved: $arch"
 $scans=@($row.scans|Where-Object {$_.result -eq 'PASS' -and $_.sha256 -eq $hash -and $_.report_sha256 -match '^[0-9a-f]{64}$' -and $_.scanner -and $_.version -and $_.signature_date})
 Require (@($scans|ForEach-Object {$_.scanner}|Sort-Object -Unique).Count -ge 2) "Need two independent scanner reports: $arch"
 $os=if($arch -eq 'x86'){@('Windows10-x86')}else{@('Windows10-x64','Windows11-x64')}
 foreach($name in $os){
  $qa=@($row.clean_windows|Where-Object {$_.os -eq $name -and $_.sha256 -eq $hash})
  Require ($qa.Count -eq 1) "Missing clean Windows report: $name"
  $q=$qa[0]
  Require ($q.standard_user_exit_code -eq 0 -and $q.standard_user_verified -eq $true -and $q.visual -eq 'PASS' -and $q.all_ivs -eq 'PASS' -and $q.no_admin -eq 'PASS' -and $q.offline -eq 'PASS' -and $q.input -eq 'PASS' -and $q.single_file -eq 'PASS' -and $q.report_sha256 -match '^[0-9a-f]{64}$') "Clean Windows gate failed: $name"
 }
}
Write-Host 'Evidence structure and binary signatures PASS. Reviewer must still verify referenced raw reports; this is not automatic release authorization.'
