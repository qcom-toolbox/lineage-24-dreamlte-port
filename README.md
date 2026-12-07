# LineageOS 24.0 (Android 17) for the Galaxy S8 Exynos (dreamlte)

LineageOS 24.0 for the SM-G950F. Instead of a new kernel (the earlier GKI 6.18
AOSP attempt is kept on the [`aosp-gki-6.18`](../../tree/aosp-gki-6.18) branch),
it keeps Samsung's downstream 4.4 kernel (with the eBPF/cgroup backports from
[acroreiser](https://github.com/acroreiser)'s LineageOS 23 trees) and teaches
LineageOS 24.0 to run on it.

See [Status.md](Status.md) for the per-feature list.

**Status: boots and is usable.** Display, touch, Wi-Fi, Bluetooth, mobile
data (4G), audio, sensors, fingerprint, vibration, NFC, rear and front cameras
(photo and video) and charging work. FBE is enabled. Kernel reports plain `4.4.302`.

## Layout

- `device/samsung/dreamlte/` - device tree (new; no LineageOS 22+ dreamlte tree existed)
- `local_manifests/` - `dreamlte.xml` (acroreiser common/kernel/vendor trees, GCC 4.9)
  and `samsung-common.xml` (LineageOS `hardware/samsung`, `device/samsung_slsi/sepolicy`)
- `patches/<project>/` - `git format-patch` series, one directory per repo
  (`/` in the path is `_`), on top of the manifest revision

## Building

```
repo init -u https://github.com/LineageOS/android.git -b lineage-24.0 --git-lfs
cp lineage-24-dreamlte-port/local_manifests/*.xml .repo/local_manifests/
repo sync -c
cp -r lineage-24-dreamlte-port/device/samsung/dreamlte device/samsung/

# apply the patches, e.g. for build/soong:
git -C build/soong am "$PWD"/lineage-24-dreamlte-port/patches/build_soong/*.patch
# ...same for every directory under patches/

source build/envsetup.sh   # bash, not zsh
lunch lineage_dreamlte-cp2a-userdebug
m bacon
```

Soong analysis needs about 60 GB of RAM + swap (tested on 30 GB RAM + 64 GB swap).

The zip's `update-binary` aborts under TWRP 3.7.0's kernel (Android 17's bionic
needs `MADV_WIPEONFORK`; the ROM kernel has it backported, TWRP's does not), so
for now flash `system.img` (after `simg2img`) and `boot.img` to `SYSTEM`/`BOOT`
directly and format `/data`.

## What had to change, and why

### Build
| Project | Change |
|---|---|
| build/blueprint | Fix a data race in `SourceRootDirs` (sorted in place from parallel parse goroutines) |
| build/soong | fsgen: skip vendor variants in the generated system image when vendor lives in `system/vendor`; cap `soong_build`'s Go heap at 40 G |
| universal8895-common | Android 17 module removals (`camera_headers`, configstore, schedulerservice), bool soong config, Lineage matrix path, power HAL namespace |
| universal8895-common | Carry `dtbhtool` + an Android 17 `mkbootimg.mk` (dropped from `hardware/samsung` after 22.2; AOSP mkbootimg lost `--dt`) |
| universal8895-common | Build the 4.4 kernel with GCC 4.9 (Lineage 24 `kernel.mk` is clang-only); don't override `HOSTCFLAGS` (glibc sysroot mismatch) |
| universal8895-common | XZ ramdisks (recovery was 1.3 MB over the partition) |
| universal8895-common | VINTF: target FCM 7, declare legacy `health@2.1` / `bluetooth.audio@2.0` |
| universal8895-common | sepolicy: drop duplicates now in `device/samsung_slsi/sepolicy` |

### Boot (found from `last_kmsg`, crash dumps and logcat on the device)
| Symptom | Fix |
|---|---|
| `SetupCgroups` fails, reboot `bootstrap-apexd-failed` | `blkio`/`schedtune` optional in vendor `cgroups.json`; kernel backport of `cpuset_v2_mode` (4.17) |
| vold SIGSEGV in `fbeEnable()` | null-check the `/metadata` fstab entry (Lineage wrapped-key change assumed one) |
| `Failed to install fscrypt key: ENOTTY` | revert AOSP's removal of the session-keyring fallback in vold, init and libkeyutils (4.4 has no `FS_IOC_ADD_ENCRYPTION_KEY`) |
| `Android 25Q4 requires kernel 5.10` | opt-in `ro.bpf.allow_legacy_kernel` in NetBpfLoad/BpfHandler (from earlier Evolution X work) |
| `filterPowerSupplyEvents.o` rejected | kernel: allow `bpf_skb_load_bytes` for socket filters; make the health filter optional (bounded loop, pre-5.3 verifier) |
| netd abort in `libnetd_updatable_init` | skip cgroup stats programs (5.10+) on legacy kernels |
| composer/surfaceflinger `gralloc-mapper is missing` | `libui.legacy_gralloc` (mapper@2.0) |
| surfaceflinger `output buffer not gpu writeable` | revert AOSP's removal of the ION sepolicy (`/dev/ion` was unlabeled, gralloc allocations failed) |
| system_server `Invalid feature flag` (aconfig `ERROR_PACKAGE_NOT_FOUND`) | no metadata partition: create the `/metadata` mountpoint and mount a tmpfs there at early-init so aconfigd can build its flag maps |

### Hardware (after first boot)
| Symptom | Fix |
|---|---|
| No sound at all (SoundPool "unable to load sound", "Failed to create audio/vorbis decoder") | drop `debug.stagefright.ccodec=0`: it limited media to OMX codecs, and Android 17 has no OMX software codecs, so there were no audio decoders |
| Primary audio HAL fails to open (`audio_route` init) | ship `mixer_gains.xml` (stock G950FXXUCDVG4 `/system/etc`), which `mixer_paths.xml` includes |
| Only 6 secondary sensors (no accel/gyro/proximity) | restore the `android.frameworks.schedulerservice@1.0` HIDL interface (+ allowlist, frozen hash) that `sensors.sensorhub.so` links against |
| Gaps between quick vibrations | use the Samsung AIDL vibrator HAL (timed_output + intensity); Lineage's legacy HAL advertises `CAP_ON_CALLBACK` but never calls back |
| TEE denials on `/data/misc/mcRegistry` | allow `tee` on `mobicore_data_file` |
| Camera HAL crashes on open (`ion_alloc_fd` fails, null mutex in `ExynosCameraBufferManager`) | Android 17 `libion` is a stub; set `libion.legacy_impl` |
| Power HAL drops every boost (`NodeLooperThread is not running`) | set `vendor.powerhal.init=1` on boot completed |
| No thermal HAL (no thermal status / battery temperature in Android) | small AIDL thermal HAL in `hardware/thermal` reading the kernel thermal zones and battery |
| Kernel version had a custom suffix instead of the stock `4.4.302` | empty `CONFIG_LOCALVERSION`, no `LOCALVERSION_AUTO`, `LOCALVERSION=` on the make line, so it matches the stock Samsung kernel |

## Boot progress

| Build | Got to | Stopped at |
|---|---|---|
| 24 | kernel | init cgroup setup |
| 25-26 | vold, FBE keys | bpfloader version gate |
| 27-28 | eBPF loaders, netd | display stack |
| 29-30 | surfaceflinger, system_server | aconfig flag storage |
| 31 | **setup wizard** | |
| 34 | **daily-usable** | |
| 35 | camera working | |
| 36 | power HAL boosts active | |
| 39 | thermal HAL | |

Not yet verified in depth: GPS fix (engine starts, no sky view tested yet)
and voice calls (no VoLTE).
