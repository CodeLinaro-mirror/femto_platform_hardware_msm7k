# Copyright (C) 2009 The Android Open Source Project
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
ifneq ($(BUILD_TINY_ANDROID),true)

LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

ifeq ($(call is-board-platform-in-list,msm7627a msm7627_surf msm7627_6x $(QSD8K_BOARD_PLATFORMS)),true)
LOCAL_SRC_FILES := \
    stagefright_surface_output_msm72xx.cpp \
    QComHardwareRenderer.cpp \
    omx_drmplay_renderer.cpp \
    QComOMXPlugin.cpp
endif

ifeq ($(call is-board-platform-in-list,msm7630_surf msm8660 msm7630_fusion msm8960),true)
LOCAL_SRC_FILES := \
    stagefright_surface_output_msm7x30.cpp \
    QComHardwareOverlayRenderer.cpp \
    QComHardwareRenderer.cpp \
    omx_drmplay_renderer.cpp \
    QComOMXPlugin.cpp
endif

LOCAL_CFLAGS := $(PV_CFLAGS_MINUS_VISIBILITY)

ifeq ($(call is-board-platform-in-list,$(MSM7K_BOARD_PLATFORMS)),true)
    ifeq ($(BOARD_USES_QCOM_AUDIO_V2), true)
        LOCAL_CFLAGS += -DSURF7x30
    endif
endif

LOCAL_C_INCLUDES:= \
        $(TOP)/frameworks/base/include/media/stagefright/openmax

LOCAL_C_INCLUDES += hardware/msm7k/libgralloc-qsd8k

ifeq ($(TARGET_USES_ION),true)
LOCAL_CFLAGS += -DUSE_ION
LOCAL_C_INCLUDES +=$(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr/include
LOCAL_ADDITIONAL_DEPENDENCIES := $(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr/
endif

LOCAL_SHARED_LIBRARIES :=       \
        libbinder               \
        libutils                \
        libcutils               \
        libdl                   \
        libui                   \
        libsurfaceflinger_client \
        libhardware

LOCAL_MODULE := libstagefrighthw

include $(BUILD_SHARED_LIBRARY)

endif # not BUILD_TINY_ANDROID
