#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

fail() { echo "ERRO: $*" >&2; exit 1; }
command -v gcc >/dev/null 2>&1 || fail "GCC nao encontrado. Execute este script dentro do MSYS2 UCRT64."
command -v pkg-config >/dev/null 2>&1 || fail "pkg-config nao encontrado. Instale mingw-w64-ucrt-x86_64-pkg-config."
command -v ldd >/dev/null 2>&1 || fail "ldd nao encontrado no MSYS2."
command -v cygpath >/dev/null 2>&1 || fail "cygpath nao encontrado no MSYS2."
command -v file >/dev/null 2>&1 || fail "file nao encontrado no MSYS2. Instale o pacote file."
command -v windres >/dev/null 2>&1 || fail "windres nao encontrado. Instale mingw-w64-ucrt-x86_64-binutils no MSYS2 UCRT64."
command -v powershell.exe >/dev/null 2>&1 || fail "PowerShell do Windows nao encontrado."
pkg-config --exists gtk+-3.0 sqlite3 || fail "GTK 3/SQLite nao estao instalados no ambiente UCRT64. Execute pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-gtk3 mingw-w64-ucrt-x86_64-sqlite3 mingw-w64-ucrt-x86_64-pkg-config."

PREFIX="$(cygpath -u "${MINGW_PREFIX:-/ucrt64}")"
OUT="$ROOT/dist"
PAYLOAD="$OUT/payload"
RUNTIME="$PAYLOAD/runtime"
SEED="$PAYLOAD/seed"
rm -rf "$PAYLOAD"
mkdir -p "$RUNTIME" "$SEED/assets" "$SEED/fotos"

echo "[1/5] Compilando HopeBridge para Windows..."
gcc -O2 -Wall -mwindows main.c src/*.c -o "$RUNTIME/main.exe" $(pkg-config --cflags --libs gtk+-3.0 sqlite3) -lm -lbcrypt

copy_tree_if_present() {
    local from="$1" to="$2"
    if [[ -d "$from" ]]; then mkdir -p "$to"; cp -a "$from"/. "$to"/; fi
}

echo "[2/5] Copiando recursos GTK e imagens..."
# Dados de runtime usados pelo GTK/GLib no Windows.
copy_tree_if_present "$PREFIX/share/themes" "$RUNTIME/share/themes"
copy_tree_if_present "$PREFIX/share/gtk-3.0" "$RUNTIME/share/gtk-3.0"
copy_tree_if_present "$PREFIX/share/icons/hicolor" "$RUNTIME/share/icons/hicolor"
copy_tree_if_present "$PREFIX/share/icons/Adwaita" "$RUNTIME/share/icons/Adwaita"
copy_tree_if_present "$PREFIX/share/glib-2.0/schemas" "$RUNTIME/share/glib-2.0/schemas"
copy_tree_if_present "$PREFIX/lib/gtk-3.0" "$RUNTIME/lib/gtk-3.0"

PIXBUF_DIR=""
for d in "$PREFIX"/lib/gdk-pixbuf-*/loaders "$PREFIX"/lib/gdk-pixbuf-*/2.*/loaders; do
    if [[ -d "$d" ]]; then PIXBUF_DIR="$d"; break; fi
done
[[ -n "$PIXBUF_DIR" ]] || fail "Nao encontrei os plugins de imagem do GDK Pixbuf em $PREFIX/lib."
PIXBUF_DEST="$RUNTIME/lib/gdk-pixbuf-2.0/2.10.0/loaders"
mkdir -p "$PIXBUF_DEST"
cp -f "$PIXBUF_DIR"/*.dll "$PIXBUF_DEST"/ 2>/dev/null || fail "Nao consegui copiar os plugins de imagem do GTK."
QUERY_LOADERS="$PREFIX/bin/gdk-pixbuf-query-loaders.exe"
[[ -f "$QUERY_LOADERS" ]] || fail "Nao encontrei $QUERY_LOADERS; instale o pacote gdk-pixbuf do UCRT64."
cp -f "$QUERY_LOADERS" "$RUNTIME/gdk-pixbuf-query-loaders.exe"

# Copia DLLs dinamicas recursivamente, incluindo dependencias de plugins que
# sao carregados em tempo de execucao (como JPG/PNG), nao apenas do main.exe.
echo "[3/5] Reunindo DLLs dinamicas necessarias..."
declare -A SEEN_FILES=()
QUEUE=("$RUNTIME/main.exe" "$RUNTIME/gdk-pixbuf-query-loaders.exe")
while IFS= read -r -d '' f; do QUEUE+=("$f"); done < <(find "$RUNTIME/lib" -type f -iname '*.dll' -print0 2>/dev/null || true)
while ((${#QUEUE[@]})); do
    f="${QUEUE[0]}"; QUEUE=("${QUEUE[@]:1}")
    [[ -f "$f" ]] || continue
    if [[ -n "${SEEN_FILES[$f]:-}" ]]; then continue; fi
    SEEN_FILES["$f"]=1
    OUT_LDD="$(ldd "$f" 2>/dev/null || true)"
    if grep -qi 'not found' <<<"$OUT_LDD"; then
        echo "$OUT_LDD" >&2
        fail "Uma DLL necessaria nao foi encontrada ao analisar $(basename "$f")."
    fi
    while IFS= read -r raw; do
        [[ -n "$raw" ]] || continue
        p="$(cygpath -u "$raw" 2>/dev/null || printf '%s' "$raw")"
        [[ -f "$p" ]] || continue
        low="${p,,}"
        case "$low" in
            */windows/system32/*|*/windows/syswow64/*|*/windows/winsxs/*|/usr/bin/msys-2.0.dll|/usr/bin/cygwin1.dll) continue ;;
        esac
        base="$(basename "$p")"
        dest="$RUNTIME/$base"
        if [[ ! -f "$dest" ]]; then
            cp -f "$p" "$dest"
            QUEUE+=("$dest")
        fi
    done < <(awk '$2 == "=>" && tolower($3) ~ /\.dll$/ {print $3}' <<<"$OUT_LDD" | sort -u)
done

# Recursos de seed sao separados do runtime para o launcher nunca substituir
# o banco/fotos depois da primeira inicializacao de cada usuario.
cp -f sistema.db "$SEED/sistema.db"
cp -f assets/hopebridge_logo.png "$SEED/assets/hopebridge_logo.png"
cp -f fotos/* "$SEED/fotos/"

# Inclui credenciais apenas no pacote-fonte para consulta do apresentador, nao
# dentro do runtime do aplicativo.
mkdir -p "$OUT"

# Compile o launcher sem GTK. O ZIP do payload sera anexado ao PE por PowerShell.
echo "[4/5] Incorporando a logo como icone do executavel e compilando o lancador..."
windres -i scripts/hopebridge_icon.rc -O coff -o "$OUT/hopebridge_icon.o" || fail "Nao foi possivel compilar o recurso do icone assets/hopebridge.ico."
gcc -O2 -Wall -Wextra -mwindows scripts/launcher_single.c "$OUT/hopebridge_icon.o" -o "$OUT/HopeBridgeLauncher.exe" || fail "Nao foi possivel compilar o lancador com o icone HopeBridge."

# Garantia basica: nao empacotar um launcher que nao seja PE Windows.
if ! file "$OUT/HopeBridgeLauncher.exe" | grep -qi 'PE32'; then fail "O lancador gerado nao parece ser um executavel Windows."; fi

echo "[5/5] Incorporando payload no executavel unico..."
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$ROOT/scripts/assemble_single_exe.ps1")" \
    -PayloadDirectory "$(cygpath -w "$PAYLOAD")" \
    -LauncherPath "$(cygpath -w "$OUT/HopeBridgeLauncher.exe")" \
    -OutputPath "$(cygpath -w "$OUT/HopeBridge.exe")"

echo
echo "Pronto: $OUT/HopeBridge.exe"
echo "Copie SOMENTE esse arquivo para outro computador Windows."
echo "O banco e as fotos ficarao em %LOCALAPPDATA%\\HopeBridge\\data e nao serao sobrescritos nas execucoes seguintes."
