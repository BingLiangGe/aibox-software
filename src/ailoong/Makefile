MKFILE_PATH               := $(abspath $(lastword $(MAKEFILE_LIST)))
CUR_PATH                  := $(abspath $(dir $(MKFILE_PATH)))
SRC_PATH                  := $(CUR_PATH)
HOME_PATH                 := $(abspath $(CUR_PATH)/../..)

include $(HOME_PATH)/build/config.mak

OUT_PATH                  := $(HOME_PATH)/build/out
OBJ_OUT_PATH              := $(OUT_PATH)/objs
SRC_RELATIVE_PATH         := $(subst $(HOME_PATH)/,,$(SRC_PATH))
TARGET_OUT_PATH           := $(OBJ_OUT_PATH)/$(SRC_RELATIVE_PATH)

AX_MODEL_PATH             := $(HOME_PATH)/src/ailoong

# output
MOD_NAME                  := ailoong
OUTPUT                    := $(TARGET_OUT_PATH)/.obj

# source
SRCS                      :=
SRCCPPS                   := $(wildcard $(AX_MODEL_PATH)/ax_loong_api.cpp)

CINCLUDE                  := -I$(SRC_PATH) \
                             -I$(AX_MODEL_PATH)/base \
							 -I$(AX_MODEL_PATH)/middleware \
							 -I$(AX_MODEL_PATH)/utilities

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
CFLAGS                    += -DAX_LOONG_BUILD_VERSION=\"$(SDK_VERSION)\"
CFLAGS                    += -DAX_LOONG_MODULE_NAME=\"$(SONAME)\"

CFLAGS                    += -Wall -O2 -ggdb3

# dependency
CLIB                      := -lstdc++ -pthread
CLIB                      += -L$(HOME_PATH)/third_party/ax/arm64/lib -lax_engine

# install
INSTALL_LIB               := $(STRIPPED_TARGET) $(DEBUG_TARGET)
MV_TARGET                 := $(INSTALL_LIB)

# link
LINK = $(CC)

include $(AXCL_BUILD_PATH)/rules.mak