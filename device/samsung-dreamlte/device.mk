#
# Copyright (C) 2026 The Android Open Source Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

DEVICE_PACKAGE_OVERLAYS += device/samsung/dreamlte/overlay

# VINTF: a device manifest.xml is mandatory (VINTF compatibility
# enforcement is now always on, PRODUCT_ENFORCE_VINTF_MANIFEST is
# obsolete/always-true) - actual HAL declarations come from each HAL
# module's own vintf_fragments, not from this file.
DEVICE_MANIFEST_FILE := device/samsung/dreamlte/vintf/manifest.xml

# Architecture
PRODUCT_CHARACTERISTICS := phone

# WiFi: brcmfmac is built into the kernel (see task #12 - BCM4361 support
# added but unverified/incomplete, missing TCM rambase constant). No
# vendor bcmdhd/wpa_supplicant-private-lib is used since brcmfmac speaks
# standard cfg80211/nl80211, unlike the downstream out-of-tree bcmdhd
# driver this device originally shipped with.
PRODUCT_PACKAGES += \
    wpa_supplicant \
    hostapd

# android.hidl.allocator@1.0-service: mandatory per the frozen VINTF
# compatibility matrix (frozen/7.xml requires
# android.hidl.allocator@1.0::IAllocator/ashmem), but base_system_ext.mk
# only includes it under PRODUCT_PACKAGES_SHIPPING_API_LEVEL_34 (i.e.
# only for devices shipping API level <=34) - which doesn't apply to us
# on a much newer API level, so it silently never gets included despite
# still being required by the frozen matrix. Adding it directly and
# unconditionally.
PRODUCT_PACKAGES += \
    android.hidl.allocator@1.0-service

# NOT wired up: camera, audio (ABOX), Bluetooth, and modem (Shannon CP)
# have no kernel driver in this tree (see task #11 - assessed out of
# scope: FIMC-IS2 is 434k lines, ABOX is a 5.7k-line undocumented IPC
# protocol). Their firmware blobs are staged in
# vendor/samsung/dreamlte/firmware/ for whenever that work resumes, but
# are deliberately NOT copied into the product here since there is
# nothing in the kernel to load or use them yet.

# Kernel
#
# Modern AOSP (build/make/core/Makefile) does not build the kernel
# in-line from TARGET_KERNEL_SOURCE the way LineageOS's build system
# does - it expects a prebuilt kernel image copied to $(PRODUCT_OUT)/kernel
# (and, for the legacy/non-GKI-vendor_boot boot.img format this device
# uses, a file named "dtb" alongside it for mkbootimg --dtb). The kernel
# is built separately from kernel/samsung/dreamlte with:
#   make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- O=<dir> gki_defconfig
#   make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- O=<dir> Image modules \
#     exynos/exynos8895-dreamlte.dtb
TARGET_KERNEL_SOURCE := kernel/samsung/dreamlte
TARGET_KERNEL_CONFIG := gki_defconfig
# console=tty0 + fbcon route kernel log text onto the phone's own
# framebuffer (CONFIG_FRAMEBUFFER_CONSOLE) so boot messages are readable
# directly on-screen with no serial cable. loglevel=8 + ignore_loglevel
# force maximum verbosity so nothing gets suppressed. This is a bring-up
# diagnostic cmdline, not the eventual production one.
BOARD_KERNEL_CMDLINE := console=ttySAC2,115200n8 console=tty0 fbcon=rotate:0 loglevel=8 ignore_loglevel androidboot.hardware=dreamlte

TARGET_PREBUILT_KERNEL := $(wildcard $(TOP)/kernel-out/arch/arm64/boot/Image)
TARGET_PREBUILT_DTB := $(wildcard $(TOP)/kernel-out/arch/arm64/boot/dts/exynos/exynos8895-dreamlte.dtb)

PRODUCT_COPY_FILES += \
    $(TARGET_PREBUILT_KERNEL):kernel \
    $(TARGET_PREBUILT_DTB):dtb

$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base.mk)
