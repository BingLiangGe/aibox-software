OS                  := linux
HOST                := arm64

MKFILE_PATH         := $(abspath $(lastword $(MAKEFILE_LIST)))
HOME_PATH           := $(abspath $(dir $(MKFILE_PATH))..)
BUILD_PATH          := $(HOME_PATH)/build

include $(BUILD_PATH)/projects/$(OS)_$(HOST)_config.mak
include $(BUILD_PATH)/version.mak
