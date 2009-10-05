ifneq ($(BUILD_TINY_ANDROID),true)

LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

LOCAL_MODULE := libaudio

LOCAL_SHARED_LIBRARIES := \
    libcutils \
    libutils \
    libmedia \
    libhardware_legacy

ifeq ($(TARGET_OS)-$(TARGET_SIMULATOR),linux-true)
    LOCAL_LDLIBS += -ldl
endif

ifneq ($(TARGET_SIMULATOR),true)
LOCAL_SHARED_LIBRARIES += libdl
endif

ifeq ($(BOARD_USES_QCOM_AUDIO_V2), true)
    LOCAL_CFLAGS += -DAUDIOV2
endif

# copy AudioFilter.csv to etc folder

copy_from := AudioFilter.csv

copy_to := $(addprefix $(TARGET_OUT_ETC)/,$(copy_from))
copy_from := $(addprefix $(LOCAL_PATH)/,$(copy_from))

$(copy_to) : PRIVATE_MODULE := system_etcdir
$(copy_to) : $(TARGET_OUT_ETC)/% : $(LOCAL_PATH)/% | $(ACP)
	$(transform-prebuilt-to-target)

ALL_PREBUILT += $(copy_to)

ifeq ($(strip $(BOARD_USES_QCOM_7x_CHIPSET)), true)

#copy AutoVolumeControl.txt to etc folder (This support is only on 7K)

copy_from := AutoVolumeControl.txt
copy_to := $(addprefix $(TARGET_OUT_ETC)/,$(copy_from))
copy_from := $(addprefix $(LOCAL_PATH)/,$(copy_from))

$(copy_to) : PRIVATE_MODULE := system_etcdir
$(copy_to) : $(TARGET_OUT_ETC)/% : $(LOCAL_PATH)/% | $(ACP)
	$(transform-prebuilt-to-target)

ALL_PREBUILT += $(copy_to)
endif

ifeq ($(strip $(BOARD_USES_QCOM_7x_CHIPSET)), true)
    LOCAL_CFLAGS += -DSURF
else ifeq ($(strip $(BOARD_USES_QCOM_8x_CHIPSET)), true)
    LOCAL_CFLAGS += -DSURF8K
endif
  
LOCAL_SRC_FILES += AudioHardware.cpp

LOCAL_CFLAGS += -fno-short-enums

ifeq ($(strip $(BOARD_USES_QCOM_HARDWARE)), true)
LOCAL_CFLAGS += -DMSM72XX_AUDIO
LOCAL_CFLAGS += -DVOC_CODEC_DEFAULT=0
endif

LOCAL_STATIC_LIBRARIES += libaudiointerface

include $(BUILD_SHARED_LIBRARY)

endif # not BUILD_TINY_ANDROID
