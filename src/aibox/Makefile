CUR_PATH                  := $(shell pwd)
SRC_PATH                  := $(CUR_PATH)
HOME_PATH                 := $(abspath $(CUR_PATH)/../..)

include $(HOME_PATH)/build/config.mak

THIRD_PARTY_PATH          := $(HOME_PATH)/third_party

AX_INC_PATH               := $(THIRD_PARTY_PATH)/ax/$(ARCH)/include
AX_LIB_PATH               := $(THIRD_PARTY_PATH)/ax/$(ARCH)/lib
AXCL_INC_PATH             := $(THIRD_PARTY_PATH)/axcl/$(ARCH)/include
AXCL_LIB_PATH             := $(THIRD_PARTY_PATH)/axcl/$(ARCH)/lib
DRM_INC_PATH              := $(THIRD_PARTY_PATH)/drm/$(ARCH)/include
DRM_LIB_PATH              := $(THIRD_PARTY_PATH)/drm/$(ARCH)/lib
FFMPEG_INC_PATH           := $(THIRD_PARTY_PATH)/ffmpeg/$(ARCH)/include
FFMPEG_LIB_PATH           := $(THIRD_PARTY_PATH)/ffmpeg/$(ARCH)/lib
EXIF_INC_PATH             := $(THIRD_PARTY_PATH)/libexif/$(ARCH)/include
EXIF_LIB_PATH             := $(THIRD_PARTY_PATH)/libexif/$(ARCH)/lib
LIVEMEDIA_INC_PATH        := $(THIRD_PARTY_PATH)/live/$(ARCH)/include
LIVEMEDIA_LIB_PATH        := $(THIRD_PARTY_PATH)/live/$(ARCH)/lib
OPENSSL_INC_PATH          := $(THIRD_PARTY_PATH)/openssl/$(ARCH)/include
OPENSSL_LIB_PATH          := $(THIRD_PARTY_PATH)/openssl/$(ARCH)/lib
SQLITE3_INC_PATH          := $(THIRD_PARTY_PATH)/sqlite3/$(ARCH)/include
SQLITE3_LIB_PATH          := $(THIRD_PARTY_PATH)/sqlite3/$(ARCH)/lib

OUT_PATH                  := $(OUT_PATH)
OBJ_OUT_PATH              := $(PRJ_OUT_PATH)/objs
SRC_RELATIVE_PATH         := $(subst $(HOME_PATH)/,,$(SRC_PATH))
TARGET_OUT_PATH           := $(OBJ_OUT_PATH)/$(SRC_RELATIVE_PATH)
AIBOX_BIN_PATH            := $(HOME_PATH)/src/aibox/bin

# output
MOD_NAME                  := aibox
OUTPUT                    := $(TARGET_OUT_PATH)/.obj

# source
SRCS                      :=
SRCCPPS                   := $(wildcard $(SRC_PATH)/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/capture/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/config/ini/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/detect/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/dispatch/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/ivps/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/log/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/pool/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/rtsp/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/stage/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/transfer/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/utils/elapsed_timer.cpp) \
                             $(wildcard $(SRC_PATH)/component/utils/framerate_ctrl_helper.cpp) \
                             $(wildcard $(SRC_PATH)/component/utils/option_helper.cpp) \
                             $(wildcard $(SRC_PATH)/component/utils/md5.cpp) \
                             $(wildcard $(SRC_PATH)/component/utils/ping4.cpp) \
                             $(wildcard $(SRC_PATH)/component/utils/print_helper.cpp) \
                             $(wildcard $(SRC_PATH)/component/utils/sps_parser.cpp) \
                             $(wildcard $(SRC_PATH)/component/vdec/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/vdec/stream/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/venc/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/vo/*.cpp) \
                             $(wildcard $(SRC_PATH)/component/yuv/*.cpp)

SRCCPPS                   += $(HOME_PATH)/src/toolkit/elapser.cpp

SRCS                      += $(HOME_PATH)/src/toolkit/axcl_fifo.c

CINCLUDE                  := -I$(SRC_PATH) \
                             -I$(AX_INC_PATH) \
                             -I$(AXCL_INC_PATH) \
                             -I$(HOME_PATH)/src/toolkit \
                             -I$(FFMPEG_INC_PATH) \
                             -I$(HOME_PATH)/third_party/cmdline/include \
                             -I$(HOME_PATH)/third_party/openssl/$(ARCH)/include \
                             -I$(HOME_PATH)/third_party/live/$(ARCH)/include/BasicUsageEnvironment \
                             -I$(HOME_PATH)/third_party/live/$(ARCH)/include/groupsock \
                             -I$(HOME_PATH)/third_party/live/$(ARCH)/include/liveMedia \
                             -I$(HOME_PATH)/third_party/live/$(ARCH)/include/UsageEnvironment \
                             -I$(HOME_PATH)/src/aibox/component/capture \
                             -I$(HOME_PATH)/src/aibox/component/config/ini \
                             -I$(HOME_PATH)/src/aibox/component/detect \
                             -I$(HOME_PATH)/src/aibox/component/dispatch \
                             -I$(HOME_PATH)/src/aibox/component/header \
                             -I$(HOME_PATH)/src/aibox/component/ivps \
                             -I$(HOME_PATH)/src/aibox/component/log \
                             -I$(HOME_PATH)/src/aibox/component/pool \
                             -I$(HOME_PATH)/src/aibox/component/rtsp \
                             -I$(HOME_PATH)/src/aibox/component/stage \
                             -I$(HOME_PATH)/src/aibox/component/transfer \
                             -I$(HOME_PATH)/src/aibox/component/utils \
                             -I$(HOME_PATH)/src/aibox/component/vdec \
                             -I$(HOME_PATH)/src/aibox/component/vdec/stream \
                             -I$(HOME_PATH)/src/aibox/component/venc \
                             -I$(HOME_PATH)/src/aibox/component/vo \
                             -I$(HOME_PATH)/src/aibox/component/yuv

OBJS                      := $(SRCS:%.c=$(OUTPUT)/%.o)
CPPOBJS                   := $(SRCCPPS:%.cpp=$(OUTPUT)/%.o)

DEPS                      := $(OBJS:%.o=%.d)
CPPDEPS                   := $(CPPOBJS:%.o=%.d)

# exec
TARGET                    := $(TARGET_OUT_PATH)/$(MOD_NAME)

# build flags
CPPFLAGS                  := --std=c++17
CFLAGS                    += -DAIBOX_BUILD_VERSION=\"$(SDK_VERSION)\"
# CFLAGS                    += -D__RTSP_UNSUPPORT__

# Independant debug
# CFLAGS                    += -D__HOST_DEBUG__

CFLAGS                    += -Wall -O2 -ggdb3

# dependency
CLIB                      := -lstdc++ -pthread -lm
CLIB                      += -Wl,-rpath-link=$(AXCL_LIB_PATH):$(AX_LIB_PATH):$(FFMPEG_LIB_PATH):$(LIVEMEDIA_LIB_PATH):$(OPENSSL_LIB_PATH):$(SQLITE3_LIB_PATH)
CLIB                      += -L$(AX_LIB_PATH) -lax_sys -lax_vdec -lax_ivps -lax_venc -lax_vo
CLIB                      += -L$(AXCL_LIB_PATH) -laxcl_rt -laxcl_pkg -laxcl_sys -laxcl_vdec -laxcl_venc -laxcl_ivps -laxcl_npu -laxcl_skel
CLIB                      += -L$(DRM_LIB_PATH) -ldrm
CLIB                      += -L$(FFMPEG_LIB_PATH) -lavcodec -lavutil -lavformat
CLIB                      += -L$(EXIF_LIB_PATH) -lexif
CLIB                      += -L$(LIVEMEDIA_LIB_PATH) -lliveMedia -lgroupsock -lBasicUsageEnvironment -lUsageEnvironment
CLIB                      += -L$(OPENSSL_LIB_PATH) -lssl -lcrypto
CLIB                      += -L$(SQLITE3_LIB_PATH) -lsqlite3

# install
INSTALL_TARGET            := $(TARGET)
INSTALL_TARGET            += $(AIBOX_BIN_PATH)/*
INSTALL_DIR               := $(MOD_TARGET_PATH)/aibox

# link
LINK = $(CC)

include $(BUILD_PATH)/rules.mak
