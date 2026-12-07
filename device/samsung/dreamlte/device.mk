#
# Copyright (C) 2019-2026 The LineageOS Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

DEVICE_PACKAGE_OVERLAYS += $(LOCAL_PATH)/overlay

# Other devices synced into this tree (dandelion, lancelot, gtactive2lte)
# are still on their Evolution X / Android 13 state and break Soong
# analysis; keep them out of the dreamlte build.
PRODUCT_SOURCE_ROOT_DIRS += \
    -device/xiaomi \
    -vendor/xiaomi \
    -kernel/xiaomi \
    -device/samsung/gtactive2lte \
    -vendor/samsung/gtactive2lte \
    -vendor/samsung/universal7870-common \
    -kernel/samsung/exynos7870 \
    -hardware/samsung_slsi-linaro

# Other SoC vendors' trees are unused on Exynos; skipping them keeps
# soong_build from running out of memory during analysis.
PRODUCT_SOURCE_ROOT_DIRS += \
    -device/qcom \
    -vendor/qcom \
    -hardware/qcom \
    -hardware/qcom-caf \
    -device/mediatek \
    -hardware/mediatek \
    -hardware/xiaomi \
    -device/google_car

# Inherit from common
$(call inherit-product, device/samsung/universal8895-common/device-common.mk)

$(call inherit-product, vendor/samsung/dreamlte/dreamlte-vendor.mk)
