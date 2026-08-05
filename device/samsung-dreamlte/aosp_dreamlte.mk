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

# System image content (AOSP-native, not a GSI - built as a full
# device-specific system image, so we skip generic_system.mk's
# GSI-oriented VNDK/treble-compat overlays and take core_64_bit.mk
# plus aosp_product.mk directly, matching how real (non-GSI) AOSP
# device trees compose their product makefiles.)
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/aosp_base_telephony.mk)
# handheld_system_ext.mk deliberately does NOT include base_system_ext.mk
# (it says so in its own comments) - but base_system_ext.mk is where the
# mandatory android.hidl.allocator@1.0-service package lives, without
# which the VINTF compatibility check fails at the very end of the
# build ("android.hidl.allocator is not declared in the VINTF manifest
# but is mandatory"). Every real product (gsi_release.mk, cuttlefish,
# telephony_system_ext.mk) includes it explicitly.
$(call inherit-product, $(SRC_TARGET_DIR)/product/base_system_ext.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/handheld_system_ext.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/telephony_system_ext.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/aosp_product.mk)

# Device-specific vendor/hardware content
$(call inherit-product, device/samsung/dreamlte/device.mk)

PRODUCT_NAME := aosp_dreamlte
PRODUCT_DEVICE := dreamlte
PRODUCT_BRAND := samsung
PRODUCT_MODEL := SM-G950F
PRODUCT_MANUFACTURER := samsung

PRODUCT_GMS_CLIENTID_BASE := android-samsung

PRODUCT_BUILD_PROP_OVERRIDES += \
    PRODUCT_NAME=dreamltexx \
    DEVICE=dreamlte
