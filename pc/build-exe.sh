#!/usr/bin/env bash
# Construit l'application Windows (micro-sans-fil-pc.exe) sans Visual Studio.
# Outils : zig (recommandé, https://ziglang.org/download) ou mingw-w64.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

BUILD="$ROOT/pc/build"
OUT="$ROOT/pc/micro-sans-fil-pc.exe"
mkdir -p "$BUILD"

# Icônes PNG + public/icon.ico (générées, non versionnées).
node scripts/generate-icons.mjs

# Ressources Windows : icône, manifeste, informations de version.
cp public/icon.ico "$BUILD/app.ico"
cp pc/app.manifest "$BUILD/app.manifest"
cat > "$BUILD/app.rc" <<'EOF'
1 ICON "app.ico"
1 24 "app.manifest"
1 VERSIONINFO
FILEVERSION 1,0,0,0
PRODUCTVERSION 1,0,0,0
FILEFLAGSMASK 0x3fL
FILEFLAGS 0x0L
FILEOS 0x40004L
FILETYPE 0x1L
FILESUBTYPE 0x0L
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904B0"
    BEGIN
      VALUE "CompanyName", "Clemlaver"
      VALUE "FileDescription", "Micro sans fil - micro du PC vers l'enceinte"
      VALUE "FileVersion", "1.0.0"
      VALUE "InternalName", "micro-sans-fil-pc"
      VALUE "OriginalFilename", "micro-sans-fil-pc.exe"
      VALUE "ProductName", "Micro sans fil"
      VALUE "ProductVersion", "1.0.0"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
EOF

if [ -n "${ZIG:-}" ] || command -v zig >/dev/null 2>&1; then
  ZIG="${ZIG:-zig}"
  echo "Compilation avec zig ($("$ZIG" version))..."
  (cd "$BUILD" && "$ZIG" rc app.rc app.res)
  "$ZIG" c++ -target x86_64-windows-gnu -std=c++17 -O2 -s -Wall -Wextra \
    -DUNICODE -D_UNICODE -I pc -Wl,--subsystem,windows \
    -o "$OUT" \
    pc/src/main.cpp pc/src/audio_engine.cpp "$BUILD/app.res" \
    -lwinmm -lgdi32 -luser32 -lmsimg32 -ldwmapi -ladvapi32
elif command -v x86_64-w64-mingw32-g++ >/dev/null 2>&1; then
  echo "Compilation avec mingw-w64..."
  (cd "$BUILD" && x86_64-w64-mingw32-windres app.rc -O coff -o app.res)
  x86_64-w64-mingw32-g++ -std=c++17 -O2 -s -Wall -Wextra \
    -DUNICODE -D_UNICODE -I pc -mwindows -static \
    -o "$OUT" \
    pc/src/main.cpp pc/src/audio_engine.cpp "$BUILD/app.res" \
    -lwinmm -lgdi32 -luser32 -lmsimg32 -ldwmapi -ladvapi32
else
  echo "Erreur : zig ou mingw-w64 est nécessaire pour construire l'application Windows." >&2
  echo "Téléchargez zig : https://ziglang.org/download" >&2
  exit 1
fi

ls -l "$OUT"
