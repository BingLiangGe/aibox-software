CUR_PATH		    := $(shell pwd)
HOME_PATH		    := $(abspath $(CUR_PATH)/../..)

include $(HOME_PATH)/build/color.mk
include $(HOME_PATH)/build/config.mak

SRC_PATH            := $(CUR_PATH)
OUT_PATH            := $(MOD_TARGET_PATH)
BUILD_PATH          := $(HOME_PATH)/build
OBJ_OUT_PATH        := $(BUILD_PATH)/objs
SRC_RELATIVE_PATH   := $(subst $(HOME_PATH)/,,$(SRC_PATH))
TARGET_OUT_PATH     := $(OBJ_OUT_PATH)/$(SRC_RELATIVE_PATH)

# output
MOD_NAME            := aibox
OUTPUT              := $(TARGET_OUT_PATH)/obj

# source
SRCS                :=
SRCCPPS             := $(wildcard $(SRC_PATH)/*.cpp) \
                       $(wildcard $(SRC_PATH)/component/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/rtsp/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/vdec/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/vdec/stream/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/log/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/stage/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/vo/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/encoder/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/mp4enc/Mpeg4Encoder.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/pool/AXPoolManager.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/utils/CommonUtils.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/utils/ElapsedTimer.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/utils/FramerateCtrlHelper.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/utils/PrintHelper.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/utils/yuv/BmpOSD.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/utils/yuv/YuvHandler.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/utils/SpsParser.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/config/ini/*.cpp) \
                       $(wildcard $(HOME_PATH)/src/common/linkage/Linker.cpp) \
                       $(HOME_PATH)/src/common/utils/ping4.cpp \
                       $(HOME_PATH)/src/common/utils/DiskHelper.cpp \
                       $(HOME_PATH)/src/common/utils/TimestampHelper.cpp

CINCLUDE            := -I$(SRC_PATH) \
                       -I$(SRC_PATH)/component \
                       -I$(HOME_PATH)/src/common/audio \
                       -I$(HOME_PATH)/src/common/config/json \
                       -I$(HOME_PATH)/src/common/config_parser \
                       -I$(HOME_PATH)/src/common/header \
                       -I$(HOME_PATH)/src/common/rtsp \
					   -I$(HOME_PATH)/src/common/vdec \
                       -I$(HOME_PATH)/src/common/encoder \
                       -I$(HOME_PATH)/src/common/vdec/stream \
                       -I$(HOME_PATH)/src/common/vdec/drv \
                       -I$(HOME_PATH)/src/common/utils \
                       -I$(HOME_PATH)/src/common/utils/yuv \
                       -I$(HOME_PATH)/src/common/linkage \
                       -I$(HOME_PATH)/src/common/log \
                       -I$(HOME_PATH)/src/common/stage \
                       -I$(HOME_PATH)/src/common/vo \
                       -I$(HOME_PATH)/src/common/pool \
                       -I$(HOME_PATH)/src/common/encoder\
                       -I$(HOME_PATH)/src/common/mp4enc \
                       -I$(HOME_PATH)/src/common/config/ini \
                       -I$(HOME_PATH)/src/common/option_helper \
                       -I$(HOME_PATH)/third_party/ax/arm64/include \
                       -I$(HOME_PATH)/third_party/ffmpeg/arm64/include \
                       -I$(HOME_PATH)/third_party/openssl/arm64/include \
                       -I$(HOME_PATH)/third_party/mp4/arm64/include \
                       -I$(HOME_PATH)/third_party/live/arm64/include/BasicUsageEnvironment \
                       -I$(HOME_PATH)/third_party/live/arm64/include/groupsock \
                       -I$(HOME_PATH)/third_party/live/arm64/include/liveMedia \
                       -I$(HOME_PATH)/third_party/live/arm64/include/UsageEnvironment \
                       -I$(HOME_PATH)/third_party/rtc/arm64/include \
                       -I$(HOME_PATH)/third_party/sqlite3/arm64/include \
                       -I$(HOME_PATH)/third_party/jsoncpp/arm64/include

 OBJS               := $(SRCS:%.c=$(OUTPUT)/%.o)
 CPPOBJS            := $(SRCCPPS:%.cpp=$(OUTPUT)/%.o)

 DEPS               := $(OBJS:%.o=%.d)
 CPPDEPS            := $(CPPOBJS:%.o=%.d)

# exec
TARGET              := $(TARGET_OUT_PATH)/$(MOD_NAME)

AX_LIB_PATH         := $(HOME_PATH)/third_party/ax/arm64/lib
FFMPEG_LIB_PATH     := $(HOME_PATH)/third_party/ffmpeg/arm64/lib
OPENSSL_LIB_PATH    := $(HOME_PATH)/third_party/openssl/arm64/lib
MP4_LIB_PATH        := $(HOME_PATH)/third_party/mp4/arm64/lib

# build flags
CPPFLAGS            := --std=c++11
CFLAGS              := $(CPPFLAGS) -Wall -Wl,-rpath-link=$(AX_LIB_PATH):$(FFMPEG_LIB_PATH):$(OPENSSL_LIB_PATH):$(MP4_LIB_PATH)
CFLAGS              += -DAPP_BUILD_VERSION=\"$(SDK_VERSION)\"
CFLAGS              += -fopenmp

# internal debug
# CFLAGS            += -D__BOX_DEBUG__

# dummy vo: not send to vo
# CFLAGS            += -D__DUMMY_VO__

# dump vdec decoded yuv saved in ./dump_stridexh_grpx_chnx.nv12.img
# CFLAGS            += -D__DUMP_VDEC_FRAME__

# dump nalu before send to vdec
# CFLAGS            += -D__DUMP_VDEC_NALU__

CFLAGS              += -D__VDEC_PP_FRAME_CTRL__

CFLAGS              += -D__LINUX_IO_API__
# CFLAGS  += -D__RECORD_VB_TIMESTAMP__

ifeq ($(debug),yes)
CFLAGS              += -D__SDK_DEBUG__

CFLAGS              += -O0 -ggdb3
else
CFLAGS              += -O2
endif

# dependency
CLIB                := -lstdc++ -pthread -lm -lrt
CLIB                += -L$(HOME_PATH)/third_party/ax/arm64/lib -lax_sys -lax_vdec -lax_ivps -lax_venc -lax_engine -lax_skel -lax_vo
CLIB                += -L$(HOME_PATH)/third_party/drm/arm64/lib -ldrm
CLIB                += -L$(HOME_PATH)/third_party/ffmpeg/arm64/lib -lavcodec -lavutil -lavformat
CLIB                += -L$(HOME_PATH)/third_party/openssl/arm64/lib -lssl -lcrypto
CLIB                += -L$(HOME_PATH)/third_party/opencv/arm64/lib -lssl -lcrypto
CLIB                += -L$(HOME_PATH)/third_party/mp4/arm64/lib -l:libmp4.a
CLIB                += -L$(HOME_PATH)/third_party/libexif/arm64/lib -lexif
CLIB                += -L$(HOME_PATH)/third_party/live/arm64/lib -lliveMedia -lgroupsock -lBasicUsageEnvironment -lUsageEnvironment
CLIB                += -L$(HOME_PATH)/third_party/rtc/arm64/lib -lloongrtcsdk
CLIB                += -L$(HOME_PATH)/third_party/sqlite3/arm64/lib -lsqlite3
CLIB                += -L$(HOME_PATH)/third_party/jsoncpp/arm64/lib -ljsoncpp

# install
INSTALL_DIR         := $(MOD_TARGET_PATH)/bin
INSTALL_TARGET      := $(TARGET)
INSTALL_TARGET      += $(SRC_PATH)/bin/*

# lib
INSTALL_LIB         := $(HOME_PATH)/third_party/rtc/arm64/lib/libloongrtcsdk.so
INSTALL_LIB         += $(HOME_PATH)/third_party/sqlite3/arm64/lib/*.so

# link
LINK = $(CC)

include $(HOME_PATH)/build/rules.mak

