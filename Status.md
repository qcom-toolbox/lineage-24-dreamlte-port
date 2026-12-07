# Main Status

- Device: Samsung Galaxy S8 Exynos (dreamlte, SM-G950F, Exynos 8895), running LineageOS 24.0 (Android 17) on the 4.4.302 kernel

> [!IMPORTANT]
> **This is an unofficial port.** The status below is from testing build #39 (2026-11-07) and changes often; how each
> fix works is in the [README](README.md) and the commits under [`patches/`](patches). SELinux is enforcing and the
> data partition is encrypted (FBE), but the build is signed with test keys.

✅ works · ⚠️ partly works / needs testing · ❌ does not work yet

| Feature | Notes | Status |
|---|---|---|
| 🥾 Boot | TWRP 3.7.0, system + boot written with `dd` (the zip installer aborts under this TWRP) | ✅ |
| 🧠 CPU | All 8 cores (4× Mongoose M2, 4× A53), interactive governor, Pixel power HAL boosts on touch / launch | ✅ |
| 💾 Storage | UFS, file-based encryption, data kept across updates | ✅ |
| 🖥️ Display | 1440×2960 Super AMOLED | ✅ |
| 🔆 Brightness | Slider and auto-brightness (TMD4906 light sensor) | ✅ |
| 👆 Touch | | ✅ |
| 🔘 Buttons | Power, volume up/down, Bixby | ✅ |
| 🔋 Battery | Percentage, voltage, temperature | ✅ |
| 🔌 USB charge | Charges, including USB-PD fast charging | ✅ |
| ⚡ Wireless charge | Qi pad | ✅ |
| 🔊 Audio | Speaker, Codec2 + Exynos decoders | ✅ |
| 🎙️ Microphone | Records room sound in videos (about −42 dB average, peaks −24 dB) | ✅ |
| 🛜 WiFi | 2.4 GHz and 5 GHz | ✅ |
| 🦷 Bluetooth | | ✅ |
| 📶 Cellular Data | 4G / LTE (tested on Sunrise CH) | ✅ |
| 📞 Calls | No VoLTE (IMS) stack, so no voice on 4G-only networks; not tested (test SIM is data-only) | ❌ |
| ✉️ SMS | Not tested (test SIM is data-only) | ⚠️ |
| 🛰️ GPS | BCM4774 starts and receives satellites; a full fix outdoors is still to test | ⚠️ |
| 🧭 Sensors | 38 sensors through the SSP sensor hub | ✅ |
| 🫆 Fingerprint | Enroll and unlock | ✅ |
| 💳 NFC | Samsung sec-nfc controller up, polls for tags when unlocked, no errors in the log; reading a tag and payments not tested (no NFC tag at hand) | ⚠️ |
| 📷 Camera | Rear 12 MP and front 8 MP photos, 1080p video | ✅ |
| 🔦 Camera Flash | Fires for photos; torch tile on / off | ✅ |
| 📳 Vibration | Samsung AIDL vibrator HAL, keyboard haptics without delay | ✅ |
| 🎬 Video | Hardware H.264 encode (Exynos MFC) for recording, playback through Codec2 | ✅ |
| 🌡️ Thermal | Own AIDL thermal HAL: CPU, GPU, ISP and battery temperatures, kernel throttling | ✅ |
| 🪵 USB | adb, MTP file transfer both ways (checksums match) | ✅ |
| 🎧 Headphone jack | Audio out and the headset microphone | ✅ |
| 🔐 SELinux | Enforcing | ✅ |

# Detailed status

## 📷 Camera

### Various functions of Camera

| Feature | Notes | Status |
|---|---|---|
| 🔙 Rear camera | 12 MP (4032×3024) photos | ✅ |
| 🤳 Front camera | 8 MP (3264×2448) photos | ✅ |
| 🎥 Video | 1080p H.264 + AAC | ✅ |
| 🔦 Flash | Auto flash fires for photos; torch on / off | ✅ |
| 🧠 Camera HAL memory | Android 17's `libion` is a stub; `libion.legacy_impl` restores the real ION allocator (the HAL crashed on open before) | ✅ |
| 🖼️ Photo quality | Fine in daylight | ✅ |

## 🧭 Sensors

### Various functions of Sensors

| Feature | Notes | Status |
|---|---|---|
| 📐 Accelerometer | LSM6DSL | ✅ |
| 🌀 Gyroscope | LSM6DSL | ✅ |
| 🧲 Magnetometer (compass) | AK09916C | ✅ |
| 🌡️ Barometer | LPS22H | ✅ |
| 👂 Proximity | TMD4906 | ✅ |
| 💡 Ambient light | TMD4906, drives auto-brightness | ✅ |
| 🚶 Step counter / detector | Sensor hub | ✅ |
| ✋ Grip | SX9320 | ✅ |
| ❤️ Heart rate | MAX86907; listed, no app tested | ⚠️ |

## 🛰️ GPS

### Various functions of GPS

| Feature | Notes | Status |
|---|---|---|
| ⚙️ Engine | `gpsd` + `lhd` start the BCM4774 (firmware 543938) through the sensor hub | ✅ |
| 📥 Assistance data | Satellite predictions (`lto2.dat`) download, network time syncs | ✅ |
| 📡 Reception | One GPS satellite seen at 21-27 dB-Hz near a window | ✅ |
| 📍 Position fix | Needs an outdoor test with [`tools/gpstest`](tools/gpstest) | ⚠️ |
| 📶 Cell-assisted (SUPL) | The GNSS 1.0 interface only takes GSM/UMTS cell IDs, so on LTE it gets none; first fix is slower, not blocked | ⚠️ |

## 🧠 CPU and performance

### Various functions of CPU

| Feature | Notes | Status |
|---|---|---|
| 📈 Frequency scaling | Interactive governor on both clusters | ✅ |
| 🚀 Power HAL | Pixel libperfmgr; started on boot (`vendor.powerhal.init`), boosts CPU and GPU minimum clocks | ✅ |
| 🌡️ Thermal | Kernel governor throttles; the HAL reports it to Android (warnings start at 42 °C battery / 85 °C CPU-GPU) | ✅ |
| 😴 Sleep / wake | Wakes in ~0.15 s | ✅ |

## 🌄 Future Development

> [!NOTE]
> Roughly in priority order.

* **GPS**: confirm a position fix outdoors; fill in the cell ID for assisted GPS
* **Calls**: VoLTE needs an IMS implementation (Samsung's is part of One UI); without it there is no voice in a 4G-only network
* **Testing** (needs a voice/SMS SIM or NFC tag): SMS, NFC tags and payments
