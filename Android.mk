common_msm_dirs := liblights librpc libgralloc-qsd8k
msm7k_dirs := $(common_msm_dirs) boot libaudio libcopybit
qsd8k_dirs := $(common_msm_dirs) libaudio-qsd8k dspcrashd libcopybit
msm7x30_dirs := $(common_msm_dirs) libaudio-msm7x30 liboverlay libcopybit
msm8660_dirs := $(common_msm_dirs) libaudio-msm8660 liboverlay libcopybit dspcrashd

ifeq ($(TARGET_BOARD_PLATFORM),msm7k)
  ifeq "$(findstring msm7630,$(TARGET_PRODUCT))" "msm7630"
    include $(call all-named-subdir-makefiles,$(msm7x30_dirs))
  else
    include $(call all-named-subdir-makefiles,$(msm7k_dirs))
  endif
else
  ifeq ($(TARGET_BOARD_PLATFORM),qsd8k)
    include $(call all-named-subdir-makefiles,$(qsd8k_dirs))
  else
    ifeq ($(TARGET_BOARD_PLATFORM),msm8660)
      include $(call all-named-subdir-makefiles,$(msm8660_dirs))
    endif
  endif
endif
