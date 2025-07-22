MKFILE_PATH               := $(abspath $(lastword $(MAKEFILE_LIST)))
CUR_PATH                  := $(abspath $(dir $(MKFILE_PATH)))
HOME_PATH                 := $(abspath $(CUR_PATH)/../..)

include $(HOME_PATH)/build/config.mak
include $(HOME_PATH)/build/config.mak

SRC_PATH                  := $(CUR_PATH)
OUT_PATH                  := $(MOD_TARGET_PATH)
BUILD_PATH                := $(HOME_PATH)/build
OBJ_OUT_PATH              := $(BUILD_PATH)/objs
SRC_RELATIVE_PATH         := $(subst $(HOME_PATH)/,,$(SRC_PATH))
TARGET_OUT_PATH           := $(OBJ_OUT_PATH)/$(SRC_RELATIVE_PATH)

# output
MOD_NAME                  := ailoong
OUTPUT                    := $(TARGET_OUT_PATH)/obj

# source
SRCS                      :=
SRCCPPS                   := $(wildcard $(SRC_PATH)/ai_loong_api.cpp)

CINCLUDE                  := -I$(SRC_PATH) \
                             -I$(SRC_PATH)/base \
							 -I$(SRC_PATH)/middleware \
							 -I$(SRC_PATH)/utilities \
							 -I$(HOME_PATH)/third_party/ax/arm64/include

OBJS                      := $(SRCCPPS:%.cpp=$(OUTPUT)/%.o)
OBJS                      += $(SRCS:%.c=$(OUTPUT)/%.o)
DEPS                      := $(OBJS:%.o=%.d)

# dynamic lib version (must)
SONAME                    := lib$(MOD_NAME).so
STRIPPED_TARGET           := $(SONAME)
DEBUG_TARGET              := lib$(MOD_NAME).debug

# build flags
CPPFLAGS                  := --std=c++17
CFLAGS                    := $(DYNAMIC_FLAG)
CFLAGS                    += -Werror -Wunused-function
CFLAGS                    += -DLOONG_AI_BUILD_VERSION=\"$(SDK_VERSION)\"
CFLAGS                    += -DLOONG_AI_MODULE_NAME=\"$(SONAME)\"
CFLAGS                    += -Wall -O2 -ggdb3

# dependency
CLIB                      := -lstdc++ -pthread
CLIB                      += -L$(HOME_PATH)/third_party/ax/arm64/lib -lax_engine

# install
INSTALL_LIB               := $(STRIPPED_TARGET) $(DEBUG_TARGET)
MV_TARGET                 := $(INSTALL_LIB)

# link
LINK = $(CC)

include $(BUILD_PATH)/rules.mak