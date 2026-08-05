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

DEVICE_PATH := device/samsung/dreamlte

# Platform
TARGET_BOARD_PLATFORM := exynos8895
TARGET_BOOTLOADER_BOARD_NAME := universal8895
BOARD_VENDOR := samsung

# Architecture
TARGET_ARCH := arm64
TARGET_ARCH_VARIANT := armv8-a
TARGET_CPU_ABI := arm64-v8a
# Exynos8895's cores are Samsung "M2" (Mongoose 2); current clang only
# knows exynos-m3/m4/m5, not m1 or m2 (confirmed via
# `clang --print-supported-cpus`). Using "generic" rather than guessing
# a mismatched reference core - correctness over marginal scheduling
# tuning.
TARGET_CPU_VARIANT := generic
TARGET_2ND_ARCH := arm
TARGET_2ND_ARCH_VARIANT := armv8-a
TARGET_2ND_CPU_ABI := armeabi-v7a
TARGET_2ND_CPU_ABI2 := armeabi
TARGET_2ND_CPU_VARIANT := cortex-a53

# Kernel
# TARGET_KERNEL_SOURCE/TARGET_KERNEL_CONFIG document where/how the kernel
# is built (see device.mk) - the actual build+copy wiring is
# TARGET_PREBUILT_KERNEL/TARGET_PREBUILT_DTB in device.mk, since modern
# AOSP does not build the kernel in-line the way LineageOS's build
# system does.
TARGET_KERNEL_SOURCE := kernel/samsung/dreamlte
TARGET_KERNEL_CONFIG := gki_defconfig

# --- Boot image: legacy (non-GKI-partition) format ---
# This is a real physical device with a fixed factory partition table
# (BOOT/RECOVERY/SYSTEM/... - confirmed directly from the device via
# `adb shell ls /dev/block/platform/11120000.ufs/by-name/`) with no
# vendor_boot or super/dynamic-partition layout. Modern AOSP defaults to
# BOARD_BOOT_HEADER_VERSION 4 + dynamic partitions, which assumes a
# partition layout this device does not have. Getting that layout would
# require repartitioning the device's real storage (rewriting the PIT) -
# a genuinely risky, hard-to-reverse operation that was deliberately not
# done. Instead this targets the legacy combined boot.img format
# (kernel + device ramdisk + DTB in one image) matching the real,
# existing partition sizes, same as what the actual exy8895 community
# ROMs for this device do.
BOARD_BOOT_HEADER_VERSION := 0
BOARD_USES_RECOVERY_AS_BOOT := false
BOARD_KERNEL_BASE := 0x10000000
BOARD_KERNEL_PAGESIZE := 2048
BOARD_MKBOOTIMG_ARGS += --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100

# --- Partitions (real sizes, read from the device's own partition table) ---
BOARD_BOOTIMAGE_PARTITION_SIZE     := 41943040
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 48234496
BOARD_SYSTEMIMAGE_PARTITION_SIZE   := 4508876800
BOARD_USERDATAIMAGE_PARTITION_SIZE := 58556678144
BOARD_CACHEIMAGE_PARTITION_SIZE    := 524288000
BOARD_FLASH_BLOCK_SIZE := 4096
TARGET_USERIMAGES_USE_EXT4 := true
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4

TARGET_COPY_OUT_VENDOR := system/vendor

# Device tree
BOARD_USES_DT := true

AB_OTA_UPDATER := false

-include vendor/samsung/dreamlte/BoardConfigVendor.mk
