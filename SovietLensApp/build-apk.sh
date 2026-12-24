#!/bin/bash
# Build a Gingerbread-signed APK. Run this inside the a6000-soviet-lens image.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
APP="$ROOT/SovietLensApp"
BUILD="$APP/build"
STUBS_SRC="$BUILD/stubs-src"
STUBS_CLS="$BUILD/stubs-classes"
CLASSES="$BUILD/classes"
DIST="$APP/dist"
ANDROID_JAR="${ANDROID_HOME:?set ANDROID_HOME}/platforms/android-16/android.jar"
TOOLS="${ANDROID_HOME}/build-tools/30.0.2"

java_line=$(java -version 2>&1 | head -n 1)
if ! printf '%s\n' "$java_line" | grep -q 'version "1\.8'; then
    echo "Нужен JDK 8, сейчас: $java_line" >&2
    echo "Запусти SovietLensApp/docker-build.sh" >&2
    exit 1
fi
test -f "$ANDROID_JAR"

rm -rf "$STUBS_SRC" "$STUBS_CLS" "$CLASSES"
mkdir -p "$STUBS_SRC" "$STUBS_CLS" "$CLASSES" "$DIST" "$BUILD/keystore"

python3 "$APP/jasmin_to_java.py" \
    "$ROOT/vendor/OpenMemories-Framework/stubs/src/main/jasmin" \
    "$STUBS_SRC"

find "$STUBS_SRC" -name '*.java' > "$BUILD/stubs.list"
javac -encoding UTF-8 -source 1.6 -target 1.6 -proc:none \
    -bootclasspath "$ANDROID_JAR" \
    -d "$STUBS_CLS" \
    @"$BUILD/stubs.list"

find "$ROOT/vendor/OpenMemories-Framework/framework/src/main/java" \
    "$APP/app/src/main/java" -name '*.java' > "$BUILD/app.list"
javac -encoding UTF-8 -source 1.6 -target 1.6 -proc:none \
    -bootclasspath "$ANDROID_JAR" \
    -classpath "$STUBS_CLS" \
    -d "$CLASSES" \
    @"$BUILD/app.list"

(cd "$BUILD" && "$TOOLS/dx" --dex --output=classes.dex "$CLASSES")
python3 - "$BUILD/classes.dex" << 'PY'
import sys
magic = open(sys.argv[1], "rb").read(8)
if magic != b"dex\n035\0":
    sys.stderr.write("unexpected dex version %r\n" % magic)
    sys.exit(1)
print("dex", magic)
PY

"$TOOLS/aapt" package -f \
    -M "$APP/app/src/main/AndroidManifest.xml" \
    -S "$APP/app/src/main/res" \
    -I "$ANDROID_JAR" \
    -F "$BUILD/unsigned.apk"
(cd "$BUILD" && "$TOOLS/aapt" add -f unsigned.apk classes.dex)

KEY="$BUILD/keystore/camera.keystore"
if [ ! -f "$KEY" ]; then
    keytool -genkeypair -v \
        -keystore "$KEY" \
        -alias androiddebugkey \
        -keyalg RSA -keysize 2048 -validity 10000 \
        -storepass android -keypass android \
        -dname "CN=Soviet Lens, OU=a6000, O=Local, C=RU" \
        -sigalg SHA1withRSA
fi

cp "$BUILD/unsigned.apk" "$BUILD/signed.apk"
if ! jarsigner \
    -sigalg SHA1withRSA -digestalg SHA1 \
    -keystore "$KEY" -storepass android -keypass android \
    "$BUILD/signed.apk" androiddebugkey
then
    cp "$BUILD/unsigned.apk" "$BUILD/signed.apk"
    SECURITY=$(mktemp)
    python3 - "$SECURITY" << 'PY'
import sys
src = "/opt/java/openjdk/conf/security/java.security"
try:
    text = open(src, encoding="utf-8").read()
except IOError:
    text = open("/opt/java/openjdk/lib/security/java.security", encoding="utf-8").read()
text = text.replace("SHA1, ", "").replace(", SHA1", "")
open(sys.argv[1], "w", encoding="utf-8").write(text)
PY
    jarsigner \
        -J-Djava.security.properties=="$SECURITY" \
        -sigalg SHA1withRSA -digestalg SHA1 \
        -keystore "$KEY" -storepass android -keypass android \
        "$BUILD/signed.apk" androiddebugkey
fi

"$TOOLS/zipalign" -f 4 "$BUILD/signed.apk" "$DIST/SovietLensAssistant.apk"
jarsigner -verify "$DIST/SovietLensAssistant.apk" >/dev/null
echo "OK $DIST/SovietLensAssistant.apk"
