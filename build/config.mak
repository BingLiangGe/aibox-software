NAME 				:= aibox
OS                  := linux

MKFILE_PATH         := $(abspath $(lastword $(MAKEFILE_LIST)))
AIBOX_HOME_PATH      := $(abspath $(dir $(MKFILE_PATH))..)
AIBOX_BUILD_PATH     := $(AIBOX_HOME_PATH)/build


HOST                := arm64
include $(AIBOX_BUILD_PATH)/projects/$(NAME)_$(OS)_$(HOST)_config.mak

AIBOX_PRJ_OUT_PATH  := $(AIBOX_BUILD_PATH)/out/$(NAME)_$(OS)_$(HOST)
AIBOX_OUT_PATH      := $(AIBOX_HOME_PATH)/out/$(NAME)_$(OS)_$(HOST)
MOD_TARGET_PATH     := $(AIBOX_OUT_PATH)

include $(AIBOX_BUILD_PATH)/version.mak

