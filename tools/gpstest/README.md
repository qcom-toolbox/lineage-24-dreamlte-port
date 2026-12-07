# GPS Test

A tiny GNSS tester: satellites in view / used, constellations, top signal
strengths (dB-Hz), time to first fix and the current position. Every update
is also logged under the `GpsTest` tag so it can be followed over adb.

Build with the host tools of a built tree (no soong run needed):

    ANDROID_BUILD_TOP=/path/to/lineage ./build.sh
    adb install -r GpsTest.apk
    adb shell pm grant org.lineageos.gpstest android.permission.ACCESS_FINE_LOCATION
    adb logcat -s GpsTest
