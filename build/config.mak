OS                  := linux

MKFILE_PATH         := $(abspath $(lastword $(MAKEFILE_LIST)))
HOME_PATH           := $(abspath $(dir $(MKFILE_PATH))..)
BUILD_PATH          := $(HOME_PATH)/build

HOST                := arm64
include $(BUILD_PATH)/projects/$(OS)_$(HOST)_config.mak

PRJ_OUT_PATH        := $(BUILD_PATH)/out/$(OS)_$(HOST)
OUT_PATH            := $(HOME_PATH)/bin/$(OS)_$(HOST)
MOD_TARGET_PATH     := $(OUT_PATH)

include $(BUILD_PATH)/version.mak
