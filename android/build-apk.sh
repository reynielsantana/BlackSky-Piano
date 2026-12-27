#!/usr/bin/env bash
# Compila el APK sin Gradle (util en maquinas sin Android Studio).
# Requiere: JDK 17, Android SDK platform 34 + build-tools 34 + NDK r26.
# Variables: JAVA_HOME, ANDROID_HOME (sdk con platforms/android-34,
# build-tools/34.0.0 y ndk/). Salida: build/BlackSky-Piano-0.3.1-android.apk
set -euo pipefail
cd "$(dirname "$0")"
: "${JAVA_HOME:?Define JAVA_HOME}"
: "${ANDROID_HOME:?Define ANDROID_HOME}"
BT="$ANDROID_HOME/build-tools/34.0.0"
JAR="$ANDROID_HOME/platforms/android-34/android.jar"
NDK_BIN="$ANDROID_HOME/ndk/toolchains/llvm/prebuilt/linux-x86_64/bin"
OUT=build; rm -rf "$OUT"; mkdir -p "$OUT/classes" "$OUT/dex" "$OUT/apk/lib"
export PATH="$JAVA_HOME/bin:$PATH"

# Nativo: arm64 (tablet), arm32 y x86_64 (emulador)
for spec in "arm64-v8a aarch64-linux-android26" "armeabi-v7a armv7a-linux-androideabi26" "x86_64 x86_64-linux-android26"; do
  set -- $spec
  mkdir -p "$OUT/apk/lib/$1"
  "$NDK_BIN/$2-clang++" -std=c++17 -O3 -ffast-math -fPIC -shared \
    -o "$OUT/apk/lib/$1/libblacksky.so" app/src/main/cpp/blacksky_jni.cpp \
    -static-libstdc++ -laaudio -llog -lz -landroid
  "$NDK_BIN/llvm-strip" "$OUT/apk/lib/$1/libblacksky.so"
done

for so in "$OUT"/apk/lib/*/libblacksky.so; do
  if "$NDK_BIN/llvm-readelf" -d "$so" | grep -q "libc++_shared"; then echo "ERROR: $so depende de libc++_shared.so no incluida" >&2; exit 1; fi
done

# Recursos + manifiesto
"$BT/aapt2" compile --dir app/src/main/res -o "$OUT/res.zip"
sed 's|<manifest |<manifest package="com.blacksky.piano" |' app/src/main/AndroidManifest.xml > "$OUT/AndroidManifest.xml"
"$BT/aapt2" link -o "$OUT/base.apk" -I "$JAR" --manifest "$OUT/AndroidManifest.xml" \
  --min-sdk-version 26 --target-sdk-version 34 --version-code 301 --version-name 0.3.1 \
  "$OUT/res.zip"

# Java -> dex
find app/src/main/java -name '*.java' > "$OUT/sources.txt"
javac -encoding UTF-8 -source 17 -target 17 -cp "$JAR" -d "$OUT/classes" @"$OUT/sources.txt"
"$BT/d8" --lib "$JAR" --min-api 26 --output "$OUT/dex" $(find "$OUT/classes" -name '*.class')

# Empaquetar, alinear y firmar (debug)
cd "$OUT/apk" && cp ../dex/classes.dex . && zip -q -r ../unsigned.apk . && cd ../..
# base.apk ya trae manifiesto+recursos: fusionar con zip
cp "$OUT/base.apk" "$OUT/merged.apk"
cd "$OUT/apk" && zip -q -0 -r ../merged.apk classes.dex lib && cd ../..
"$BT/zipalign" -f 4 "$OUT/merged.apk" "$OUT/aligned.apk"
KS=debug.keystore
if [ ! -f "$KS" ]; then
  keytool -genkeypair -keystore "$KS" -storepass android -keypass android \
    -alias blacksky -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=BlackSky Piano, O=BlackSky, C=DO" >/dev/null 2>&1
fi
"$BT/apksigner" sign --ks "$KS" --ks-pass pass:android --key-pass pass:android \
  --out "$OUT/BlackSky-Piano-0.3.1-android.apk" "$OUT/aligned.apk"
"$BT/apksigner" verify --verbose "$OUT/BlackSky-Piano-0.3.1-android.apk" | head -3
ls -lh "$OUT/BlackSky-Piano-0.3.1-android.apk"
