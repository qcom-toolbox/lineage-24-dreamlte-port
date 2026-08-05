# AOSP Android 17 port — Samsung Galaxy S8 Exynos (dreamlte)

An attempt to bring up AOSP Android 17 (`android17-release`, GKI kernel
6.18) on the Samsung Galaxy S8 Exynos (SM-G950F, codename `dreamlte`,
Exynos 8895), a 2017 device with no prior AOSP-17-era support. Built on
top of the GKI common kernel and mainline Linux's existing (minimal)
exynos8895 support, backporting the rest from Samsung's downstream 4.4
kernel where a real analog existed to adapt.

(Yes, Android 17 mandates kernel 6.18. Yes, this phone shipped with 3.4
and Samsung's own official support tapped out at 4.4. No, GKI's version
requirements did not ask this phone how it felt about any of that.)

**Status: does not boot yet.** The kernel and a full AOSP userspace
build both compile and link successfully, and a flashable image was
produced, but on real hardware it hangs at the Samsung boot logo with
no USB/adb enumeration. Actively being bisected - see
[Known issues](#known-issues).

## What's in here

- `kernel/samsung-dreamlte/` - GKI android17-6.18 kernel with backported
  Exynos 8895 support
- `device/samsung-dreamlte/` - AOSP device tree (BoardConfig, product
  makefiles, kernel wiring, VINTF manifest)
- `vendor/samsung-dreamlte/` - vendor tree scaffolding (no proprietary
  binaries included - see [Proprietary blobs](#proprietary-blobs))

## Subsystem status

| Subsystem | Status | Notes |
|---|---|---|
| UFS storage | Compiled, DTB-verified | Reuses exynos7's PHY calibration data (justified by an exact register-value match against downstream) |
| Power domains (16) | Compiled, DTB-verified | Real PMU_ALIVE addresses transcribed from downstream |
| GPU (Mali-G71 / Panfrost) | Compiled, DTB-verified | Mainline Panfrost already supports this silicon; only needed DT wiring |
| DSIM (MIPI-DSI host) | Compiled, DTB-verified | New register-offset table transcribed from downstream; reuses exynos7870's bit-position constants |
| CMU_DPU0 clock controller | Compiled, DTB-verified | Missing piece mainline needed for DSIM/DECON; real register offsets from Samsung's cmucal-sfr.c |
| DECON/DPP/DMA (display compositor) | Compiled, **unverified on hardware** | From-scratch driver, no mainline analog existed. Single window, DSI command mode only. Currently disabled while bisecting the boot hang. |
| Panel (S6E3HA6) | Compiled | Reuses mainline's S6E3HA2 driver data (same panel family); `reset-gpios` intentionally left unset - the exact pin wasn't confirmed from any source, so probe fails cleanly instead of guessing |
| Wi-Fi (BCM4361 / brcmfmac) | Partial | Real PCI/chip IDs added; missing the SRAM firmware-load base address, which isn't documented anywhere found |
| Camera (FIMC-IS2) | **Not attempted** | Downstream driver is ~434,000 lines - assessed as out of scope for a from-scratch port |
| Audio (ABOX) | **Not attempted** | Downstream driver is ~5,700 lines built around an undocumented custom IPC protocol - same call |
| Modem (Shannon CP) | **Not attempted** | Same class of problem as audio, plus the downstream reference source itself is partially corrupted |

## Known issues

**Boot hangs at the Samsung logo, zero USB/adb enumeration.** Bisection
so far:

1. Disabled DECON/DSIM entirely (falls back to mainline's
   `simple-framebuffer` node) + enabled `CONFIG_FRAMEBUFFER_CONSOLE` so
   kernel log text would render directly on-screen if the kernel were
   running - screen still shows the exact same static bootloader splash,
   no change at all.
2. Appended a `SEANDROIDENFORCE` trailer to `boot.img` (a known Samsung
   S-Boot requirement standard AOSP `mkbootimg` doesn't add) - no change.

Since custom recovery (TWRP) boots fine on the same physical unit, the
bootloader clearly can execute non-stock images - so the working
hypothesis is that S-Boot enforces signature verification on the BOOT
partition specifically (separate from whatever let a custom RECOVERY
image through), rather than a driver bug. Not yet confirmed.

## Proprietary blobs

Camera/audio/Bluetooth/modem firmware and vendor userspace blobs were
extracted from a real device for reference during development but are
**deliberately not included in this repository** - they're Samsung's
copyrighted binaries, not something to redistribute. If you're
reproducing this work you'll need to extract your own from a device you
own, matching the file list a stock `dreamlte` vendor tree's
`proprietary-files.txt` expects.

## Building

This tree is meant to be dropped into an AOSP `android17-release` repo
checkout at:

```
kernel/samsung/dreamlte
device/samsung/dreamlte
vendor/samsung/dreamlte
```

Kernel (built separately, then wired in as a prebuilt - see
`device/samsung-dreamlte/device.mk` for why):

```
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- O=<dir> gki_defconfig
# enable ARCH_EXYNOS, SCSI_UFS_EXYNOS, DRM_PANFROST, DRM_EXYNOS8895_DECON,
# DRM_SAMSUNG_DSIM, EXYNOS_PM_DOMAINS (see task history / commit log)
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- O=<dir> Image modules \
  exynos/exynos8895-dreamlte.dtb
```

AOSP:

```
source build/envsetup.sh
lunch aosp_dreamlte-trunk_staging-userdebug
m
```

## License

`kernel/` is GPL-2.0 (inherited from the Linux kernel; see
`kernel/samsung-dreamlte/COPYING`). `device/` and `vendor/` are
Apache-2.0, per their own file headers. The top-level `LICENSE` file is
GPL-2.0, matching the majority of the code by volume.

## Credits / prior art

- [exynos8895 GitHub org](https://github.com/exynos8895) - original
  LineageOS 17.1 device/vendor/kernel trees used as a starting reference
- [exynos-linux-stable/dreamlte](https://github.com/exynos-linux-stable/dreamlte) -
  downstream 4.4 kernel with mainline merged in, the primary source for
  every real register value backported here
- Mainline Linux's existing minimal exynos8895 support (clock, pinctrl,
  UFS core, Panfrost, DSIM scaffolding)
- The `acroreiser`/`exy8895` community's more recent LineageOS 22/23
  builds, which proved current-Android support on this SoC is possible
  at all
