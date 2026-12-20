param(
    [Parameter(Mandatory=$true)][string]$PayloadDirectory,
    [Parameter(Mandatory=$true)][string]$LauncherPath,
    [Parameter(Mandatory=$true)][string]$OutputPath
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$PayloadDirectory = [IO.Path]::GetFullPath($PayloadDirectory)
$LauncherPath = [IO.Path]::GetFullPath($LauncherPath)
$OutputPath = [IO.Path]::GetFullPath($OutputPath)
$parent = Split-Path -Parent $OutputPath
New-Item -ItemType Directory -Path $parent -Force | Out-Null
$zipPath = Join-Path $parent 'HopeBridge_payload_temp.zip'
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
if (Test-Path -LiteralPath $OutputPath) { Remove-Item -LiteralPath $OutputPath -Force }
[IO.Compression.ZipFile]::CreateFromDirectory($PayloadDirectory, $zipPath, [IO.Compression.CompressionLevel]::Optimal, $false)
$launcher = [IO.File]::ReadAllBytes($LauncherPath)
$payload = [IO.File]::ReadAllBytes($zipPath)
$length = [BitConverter]::GetBytes([UInt64]$payload.LongLength)
$magic = [Text.Encoding]::ASCII.GetBytes('HOPEBRIDGEZIP001')
if ($magic.Length -ne 16) { throw 'Assinatura interna tem comprimento incorreto.' }
$footer = New-Object byte[] 24
[Array]::Copy($length, 0, $footer, 0, 8)
[Array]::Copy($magic, 0, $footer, 8, 16)
$stream = [IO.File]::Open($OutputPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
try {
    $stream.Write($launcher, 0, $launcher.Length)
    $stream.Write($payload, 0, $payload.Length)
    $stream.Write($footer, 0, $footer.Length)
} finally { $stream.Dispose() }
Remove-Item -LiteralPath $zipPath -Force
Write-Host "Executavel unico criado: $OutputPath"
Write-Host ("Tamanho: {0:N1} MB" -f ((Get-Item -LiteralPath $OutputPath).Length / 1MB))
