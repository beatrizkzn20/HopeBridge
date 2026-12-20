/*
 * HopeBridge single-file launcher (Windows/UCRT64).
 * The ZIP payload is appended after the PE executable. A 24-byte footer stores
 * the payload length and signature, allowing this small launcher to extract
 * the bundled GTK runtime without needing GTK itself.
 */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <wchar.h>
#include <string.h>
#include <stdlib.h>

#define FOOTER_SIZE 24
static const unsigned char PAYLOAD_MAGIC[16] = "HOPEBRIDGEZIP001";

static const char POWERSHELL_SCRIPT[] =
"param([string]$ZipPath, [string]$Root, [string]$Data, [string]$ExecutablePath)\r\n"
"$ErrorActionPreference = 'Stop'\r\n"
"$ProgressPreference = 'SilentlyContinue'\r\n"
"try {\r\n"
"  New-Item -ItemType Directory -Path $Root -Force | Out-Null\r\n"
"  New-Item -ItemType Directory -Path $Data -Force | Out-Null\r\n"
"  $Package = Join-Path $Root 'package'\r\n"
"  $Runtime = Join-Path $Package 'runtime'\r\n"
"  $Seed = Join-Path $Package 'seed'\r\n"
"  $HashFile = Join-Path $Root '.bundle-hash'\r\n"
"  $CurrentHash = (Get-FileHash -LiteralPath $ExecutablePath -Algorithm SHA256).Hash\r\n"
"  $OldHash = ''\r\n"
"  if (Test-Path -LiteralPath $HashFile) { $OldHash = (Get-Content -LiteralPath $HashFile -Raw).Trim() }\r\n"
"  if (!(Test-Path -LiteralPath (Join-Path $Runtime 'main.exe')) -or $OldHash -ne $CurrentHash) {\r\n"
"    $Stage = Join-Path $Root ('package.installing.' + [guid]::NewGuid().ToString('N'))\r\n"
"    if (Test-Path -LiteralPath $Stage) { Remove-Item -LiteralPath $Stage -Recurse -Force }\r\n"
"    New-Item -ItemType Directory -Path $Stage -Force | Out-Null\r\n"
"    Expand-Archive -LiteralPath $ZipPath -DestinationPath $Stage -Force\r\n"
"    if (!(Test-Path -LiteralPath (Join-Path $Stage 'runtime\\main.exe')) -or !(Test-Path -LiteralPath (Join-Path $Stage 'seed\\sistema.db'))) { throw 'O pacote incorporado esta incompleto.' }\r\n"
"    if (Test-Path -LiteralPath $Package) {\r\n"
"      $OldPackage = Join-Path $Root ('package.old.' + [guid]::NewGuid().ToString('N'))\r\n"
"      Move-Item -LiteralPath $Package -Destination $OldPackage\r\n"
"    }\r\n"
"    Move-Item -LiteralPath $Stage -Destination $Package\r\n"
"    Set-Content -LiteralPath $HashFile -Value $CurrentHash -Encoding ascii\r\n"
"    if ($OldPackage -and (Test-Path -LiteralPath $OldPackage)) { Remove-Item -LiteralPath $OldPackage -Recurse -Force -ErrorAction SilentlyContinue }\r\n"
"  }\r\n"
"  $Marker = Join-Path $Data '.seed-initialized'\r\n"
"  if (!(Test-Path -LiteralPath $Marker)) {\r\n"
"    $DbPath = Join-Path $Data 'sistema.db'\r\n"
"    if (!(Test-Path -LiteralPath $DbPath)) {\r\n"
"      Copy-Item -LiteralPath (Join-Path $Seed 'sistema.db') -Destination $DbPath\r\n"
"      foreach ($FolderName in @('assets','fotos')) {\r\n"
"        $Src = Join-Path $Seed $FolderName; $Dst = Join-Path $Data $FolderName\r\n"
"        New-Item -ItemType Directory -Path $Dst -Force | Out-Null\r\n"
"        if (Test-Path -LiteralPath $Src) { Copy-Item -Path (Join-Path $Src '*') -Destination $Dst -Recurse -Force }\r\n"
"      }\r\n"
"    } elseif (!(Test-Path -LiteralPath (Join-Path $Data 'assets\\hopebridge_logo.png'))) {\r\n"
"      New-Item -ItemType Directory -Path (Join-Path $Data 'assets') -Force | Out-Null\r\n"
"      Copy-Item -LiteralPath (Join-Path $Seed 'assets\\hopebridge_logo.png') -Destination (Join-Path $Data 'assets\\hopebridge_logo.png') -ErrorAction SilentlyContinue\r\n"
"    }\r\n"
"    New-Item -ItemType File -Path $Marker -Force | Out-Null\r\n"
"  }\r\n"
"  $LoaderDir = Join-Path $Runtime 'lib\\gdk-pixbuf-2.0\\2.10.0\\loaders'\r\n"
"  $CachePath = Join-Path $Runtime 'lib\\gdk-pixbuf-2.0\\2.10.0\\loaders.cache'\r\n"
"  $QueryLoaders = Join-Path $Runtime 'gdk-pixbuf-query-loaders.exe'\r\n"
"  if (!(Test-Path -LiteralPath $CachePath) -and (Test-Path -LiteralPath $QueryLoaders) -and (Test-Path -LiteralPath $LoaderDir)) {\r\n"
"    $LoaderFiles = @(Get-ChildItem -LiteralPath $LoaderDir -Filter '*.dll' -File | ForEach-Object { $_.FullName })\r\n"
"    if ($LoaderFiles.Count -eq 0) { throw 'Os plugins de imagem do GTK nao foram encontrados.' }\r\n"
"    $CacheLines = & $QueryLoaders @LoaderFiles 2>$null\r\n"
"    if ($LASTEXITCODE -ne 0 -or !$CacheLines) { throw 'Nao foi possivel preparar o cache de imagens do GTK.' }\r\n"
"    [System.IO.File]::WriteAllLines($CachePath, [string[]]$CacheLines, [System.Text.Encoding]::ASCII)\r\n"
"  }\r\n"
"  if (!(Test-Path -LiteralPath $CachePath)) { throw 'O cache de imagens do GTK nao foi criado.' }\r\n"
"  $env:HOPEBRIDGE_DATA_DIR = $Data\r\n"
"  $env:GTK_DATA_PREFIX = $Runtime\r\n"
"  $env:GTK_EXE_PREFIX = $Runtime\r\n"
"  $env:GTK_PATH = Join-Path $Runtime 'lib\\gtk-3.0'\r\n"
"  $env:GSETTINGS_SCHEMA_DIR = Join-Path $Runtime 'share\\glib-2.0\\schemas'\r\n"
"  $env:GDK_PIXBUF_MODULEDIR = $LoaderDir\r\n"
"  $env:GDK_PIXBUF_MODULE_FILE = $CachePath\r\n"
"  $env:PATH = $Runtime + ';' + $env:PATH\r\n"
"  Start-Process -FilePath (Join-Path $Runtime 'main.exe') -WorkingDirectory $Runtime\r\n"
"  exit 0\r\n"
"} catch {\r\n"
"  try { $_ | Out-String | Set-Content -LiteralPath (Join-Path $Root 'inicializacao.log') -Encoding UTF8 } catch {}\r\n"
"  exit 1\r\n"
"}\r\n";

static int copiar_payload_zip(const wchar_t *exe_path, const wchar_t *zip_path) {
    FILE *in = _wfopen(exe_path, L"rb");
    if (!in) return 0;
    if (_fseeki64(in, 0, SEEK_END) != 0) { fclose(in); return 0; }
    __int64 tamanho = _ftelli64(in);
    if (tamanho < FOOTER_SIZE || _fseeki64(in, tamanho - FOOTER_SIZE, SEEK_SET) != 0) { fclose(in); return 0; }
    unsigned char footer[FOOTER_SIZE];
    if (fread(footer, 1, sizeof(footer), in) != sizeof(footer) || memcmp(footer + 8, PAYLOAD_MAGIC, 16) != 0) { fclose(in); return 0; }
    uint64_t payload_len = 0;
    memcpy(&payload_len, footer, sizeof(payload_len));
    if (payload_len == 0 || payload_len > (uint64_t)(tamanho - FOOTER_SIZE)) { fclose(in); return 0; }
    __int64 inicio = tamanho - FOOTER_SIZE - (__int64)payload_len;
    if (_fseeki64(in, inicio, SEEK_SET) != 0) { fclose(in); return 0; }
    FILE *out = _wfopen(zip_path, L"wb");
    if (!out) { fclose(in); return 0; }
    unsigned char buffer[1024 * 128];
    uint64_t restantes = payload_len;
    int ok = 1;
    while (restantes > 0) {
        size_t pedir = restantes > sizeof(buffer) ? sizeof(buffer) : (size_t)restantes;
        size_t n = fread(buffer, 1, pedir, in);
        if (n != pedir || fwrite(buffer, 1, n, out) != n) { ok = 0; break; }
        restantes -= n;
    }
    if (fclose(out) != 0) ok = 0;
    fclose(in);
    return ok;
}

static int escrever_script(const wchar_t *script_path) {
    FILE *f = _wfopen(script_path, L"wb");
    if (!f) return 0;
    size_t len = strlen(POWERSHELL_SCRIPT);
    int ok = fwrite(POWERSHELL_SCRIPT, 1, len, f) == len;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE anterior, LPSTR cmdShow, int show) {
    (void)instance; (void)anterior; (void)cmdShow; (void)show;
    wchar_t exe[MAX_PATH * 4];
    DWORD nexe = GetModuleFileNameW(NULL, exe, (DWORD)(sizeof(exe) / sizeof(exe[0])));
    if (nexe == 0 || nexe >= (DWORD)(sizeof(exe) / sizeof(exe[0]))) {
        MessageBoxW(NULL, L"Nao foi possivel localizar o arquivo HopeBridge.exe.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    wchar_t *local = _wgetenv(L"LOCALAPPDATA");
    if (!local || !*local) {
        MessageBoxW(NULL, L"O Windows nao informou a pasta LocalAppData deste usuario.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    wchar_t root[MAX_PATH * 4], data[MAX_PATH * 4], temp[MAX_PATH * 4], zip_path[MAX_PATH * 4], ps_path[MAX_PATH * 4];
    if (swprintf(root, sizeof(root)/sizeof(root[0]), L"%ls\\HopeBridge", local) < 0 ||
        swprintf(data, sizeof(data)/sizeof(data[0]), L"%ls\\data", root) < 0) {
        MessageBoxW(NULL, L"O caminho de dados e muito longo.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!CreateDirectoryW(root, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        MessageBoxW(NULL, L"Nao foi possivel criar a pasta de dados do HopeBridge.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    DWORD nt = GetTempPathW((DWORD)(sizeof(temp)/sizeof(temp[0])), temp);
    if (nt == 0 || nt >= (DWORD)(sizeof(temp)/sizeof(temp[0]))) {
        MessageBoxW(NULL, L"Nao foi possivel localizar uma pasta temporaria do Windows.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (swprintf(zip_path, sizeof(zip_path)/sizeof(zip_path[0]), L"%lsHopeBridge_%lu.zip", temp, (unsigned long)GetCurrentProcessId()) < 0 ||
        swprintf(ps_path, sizeof(ps_path)/sizeof(ps_path[0]), L"%lsHopeBridge_%lu.ps1", temp, (unsigned long)GetCurrentProcessId()) < 0) {
        MessageBoxW(NULL, L"Nao foi possivel preparar os arquivos temporarios.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!copiar_payload_zip(exe, zip_path) || !escrever_script(ps_path)) {
        DeleteFileW(zip_path); DeleteFileW(ps_path);
        MessageBoxW(NULL, L"O pacote interno esta ausente ou corrompido. Gere novamente o executavel pelo projeto.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    wchar_t command[32768];
    int ncmd = swprintf(command, sizeof(command)/sizeof(command[0]),
        L"powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"%ls\" -ZipPath \"%ls\" -Root \"%ls\" -Data \"%ls\" -ExecutablePath \"%ls\"",
        ps_path, zip_path, root, data, exe);
    if (ncmd < 0 || ncmd >= (int)(sizeof(command)/sizeof(command[0]))) {
        DeleteFileW(zip_path); DeleteFileW(ps_path);
        MessageBoxW(NULL, L"A linha de inicializacao ficou muito longa.", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si)); ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    BOOL criado = CreateProcessW(NULL, command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (!criado) {
        DeleteFileW(zip_path); DeleteFileW(ps_path);
        MessageBoxW(NULL, L"Nao foi possivel iniciar o preparador do HopeBridge (PowerShell).", L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD codigo = 1; GetExitCodeProcess(pi.hProcess, &codigo);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    DeleteFileW(zip_path); DeleteFileW(ps_path);
    if (codigo != 0) {
        wchar_t msg[1024];
        swprintf(msg, sizeof(msg)/sizeof(msg[0]), L"Nao foi possivel preparar ou iniciar o HopeBridge. Consulte o arquivo:\n%ls\\inicializacao.log", root);
        MessageBoxW(NULL, msg, L"HopeBridge", MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
