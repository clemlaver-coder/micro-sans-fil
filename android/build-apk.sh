#!/usr/bin/env bash
# Construit l'APK Android sans Gradle : aapt2 + javac + d8 + zipalign + apksigner.
# Prérequis : JDK 17, SDK Android (ANDROID_HOME) avec platforms;android-35 et build-tools;35.0.0,
# et Node.js pour générer l'icône (scripts/generate-icons.mjs).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$ROOT/.." && pwd)"
PKG_DIR="com/clemlaver/microsansfil"

# --- SDK Android ---
SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
if [ -z "$SDK" ]; then
  for candidate in "$HOME/Android/Sdk" "$HOME/android-sdk" /usr/lib/android-sdk; do
    if [ -d "$candidate/platforms" ]; then
      SDK="$candidate"
      break
    fi
  done
fi
if [ -z "$SDK" ]; then
  echo "SDK Android introuvable. Définissez ANDROID_HOME." >&2
  exit 1
fi

BUILD_TOOLS="$SDK/build-tools/35.0.0"
if [ ! -d "$BUILD_TOOLS" ]; then
  BUILD_TOOLS="$(ls -d "$SDK"/build-tools/* | sort -V | tail -1)"
fi
PLATFORM="$SDK/platforms/android-35"
if [ ! -f "$PLATFORM/android.jar" ]; then
  PLATFORM="$(ls -d "$SDK"/platforms/android-* | sort -V | tail -1)"
fi
ANDROID_JAR="$PLATFORM/android.jar"
echo "SDK       : $SDK"
echo "Outils    : $BUILD_TOOLS"
echo "Plateforme: $PLATFORM"

# --- Javac / keytool ---
JAVAC="javac"
KEYTOOL="keytool"
if [ -n "${JAVA_HOME:-}" ] && [ -x "$JAVA_HOME/bin/javac" ]; then
  JAVAC="$JAVA_HOME/bin/javac"
  KEYTOOL="$JAVA_HOME/bin/keytool"
fi

# --- Icône (générée par le script Node du projet) ---
MIPMAP="$ROOT/res/mipmap-xxxhdpi"
if command -v node >/dev/null 2>&1 && [ -f "$REPO/scripts/generate-icons.mjs" ]; then
  node "$REPO/scripts/generate-icons.mjs" >/dev/null
  mkdir -p "$MIPMAP"
  cp "$REPO/public/icon-192.png" "$MIPMAP/ic_launcher.png"
fi
if [ ! -f "$MIPMAP/ic_launcher.png" ]; then
  echo "Icône manquante : $MIPMAP/ic_launcher.png" >&2
  exit 1
fi

# --- Nettoyage ---
OUT="$ROOT/build"
rm -rf "$OUT"
mkdir -p "$OUT/gen" "$OUT/classes" "$OUT/dex"

# --- Ressources ---
"$BUILD_TOOLS/aapt2" compile --dir "$ROOT/res" -o "$OUT/res.zip"
"$BUILD_TOOLS/aapt2" link \
  -o "$OUT/base.apk" \
  -I "$ANDROID_JAR" \
  --manifest "$ROOT/AndroidManifest.xml" \
  -R "$OUT/res.zip" \
  --java "$OUT/gen" \
  --auto-add-overlay \
  --min-sdk-version 24 \
  --target-sdk-version 35 \
  --version-code 1 \
  --version-name 1.0.0

# --- Code Java ---
"$JAVAC" -encoding UTF-8 --release 8 \
  -classpath "$ANDROID_JAR" \
  -d "$OUT/classes" \
  "$OUT/gen/$PKG_DIR/R.java" \
  $(find "$ROOT/src" -name '*.java')

# --- Conversion en DEX ---
"$BUILD_TOOLS/d8" --release --lib "$ANDROID_JAR" --min-api 24 --output "$OUT/dex" \
  $(find "$OUT/classes" -name '*.class')

# --- Assemblage de l'APK ---
cp "$OUT/base.apk" "$OUT/unsigned.apk"
(cd "$OUT/dex" && zip -q -j "$OUT/unsigned.apk" classes.dex)
"$BUILD_TOOLS/zipalign" -f -p 4 "$OUT/unsigned.apk" "$OUT/aligned.apk"

# --- Signature (clé de développement, suffisante pour installer l'APK soi-même) ---
KEYSTORE="$OUT/debug.keystore"
"$KEYTOOL" -genkeypair -keystore "$KEYSTORE" -storepass android -keypass android \
  -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 \
  -dname "CN=Android Debug,O=Android,C=US" >/dev/null 2>&1

"$BUILD_TOOLS/apksigner" sign \
  --ks "$KEYSTORE" --ks-key-alias androiddebugkey \
  --ks-pass pass:android --key-pass pass:android \
  --min-sdk-version 24 \
  --out "$ROOT/micro-sans-fil.apk" "$OUT/aligned.apk"

"$BUILD_TOOLS/apksigner" verify "$ROOT/micro-sans-fil.apk"
ls -la "$ROOT/micro-sans-fil.apk"
echo "APK prêt : $ROOT/micro-sans-fil.apk"
