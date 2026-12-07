#!/bin/bash
# Build the GPS test APK with the tree's host tools (no soong needed).
set -e
cd "$(dirname "$0")"
T=${ANDROID_BUILD_TOP:?set ANDROID_BUILD_TOP to the LineageOS tree}
B=$T/out/host/linux-x86/bin
JDK=$T/prebuilts/jdk/jdk21/linux-x86/bin
AJ=$T/prebuilts/sdk/current/public/android.jar
rm -rf build && mkdir -p build/classes build/dex
$B/aapt2 link -o build/base.apk -I $AJ --manifest AndroidManifest.xml
$JDK/javac -source 17 -target 17 -classpath $AJ -d build/classes $(find src -name '*.java')
$B/d8 --min-api 31 --lib $AJ --output build/dex $(find build/classes -name '*.class')
cp build/base.apk build/unsigned.apk
(cd build/dex && zip -q ../unsigned.apk classes.dex)
$B/zipalign -f 4 build/unsigned.apk build/aligned.apk
$B/apksigner sign --key $T/build/make/target/product/security/testkey.pk8 \
    --cert $T/build/make/target/product/security/testkey.x509.pem \
    --out GpsTest.apk build/aligned.apk
echo built $(pwd)/GpsTest.apk
