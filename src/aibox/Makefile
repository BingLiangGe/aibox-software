CUR_PATH		    := $(shell pwd)
HOME_PATH		    := $(abspath $(CUR_PATH)/../..)

include $(HOME_PATH)/build/color.mk
include $(HOME_PATH)/build/config.mak

PRJ_OUT_HOME        := $(HOME_PATH)/build/out
OBJ_OUT_PATH        := $(PRJ_OUT_HOME)/objs
PRJ_PKG_PATH        := $(HOME_PATH)
SRC_PATH            := $(CUR_PATH)
SRC_RELATIVE_PATH   := $(subst $(HOME_PATH)/,,$(SRC_PATH))
TARGET_OUT_PATH     := $(OBJ_OUT_PATH)/$(SRC_RELATIVE_PATH)
ROOTFS_TARGET_PATH  := $(PRJ_PKG_PATH)
COMMON_SRC_PATH     := $(HOME_PATH)/src/common
DEMO_BIN_PATH       := $(HOME_PATH)/src/aibox/bin
THIRD_PARTY_PATH    := $(HOME_PATH)/third_party

# output
MOD_NAME            := aibox
OUTPUT              := $(TARGET_OUT_PATH)/obj

# source
SRCS                :=
SRCCPPS             := $(wildcard $(SRC_PATH)/*.cpp) \
                       $(wildcard $(SRC_PATH)/component/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/rtsp/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/vdec/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/vdec/stream/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/log/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/stage/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/vo/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/encoder/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/mp4enc/Mpeg4Encoder.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/pool/AXPoolManager.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/utils/ElapsedTimer.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/utils/FramerateCtrlHelper.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/utils/PrintHelper.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/utils/yuv/BmpOSD.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/utils/yuv/YuvHandler.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/utils/SpsParser.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/config/ini/*.cpp) \
                       $(wildcard $(COMMON_SRC_PATH)/linkage/Linker.cpp) \
                       $(COMMON_SRC_PATH)/utils/ping4.cpp \
                       $(COMMON_SRC_PATH)/utils/DiskHelper.cpp \
                       $(COMMON_SRC_PATH)/utils/TimestampHelper.cpp

CINCLUDE            := -I$(SRC_PATH) \
                       -I$(SRC_PATH)/component \
                       -I$(COMMON_SRC_PATH)/audio \
                       -I$(COMMON_SRC_PATH)/config/json \
                       -I$(COMMON_SRC_PATH)/config_parser \
                       -I$(COMMON_SRC_PATH)/header \
                       -I$(COMMON_SRC_PATH)/rtsp \
					   -I$(COMMON_SRC_PATH)/vdec \
                       -I$(COMMON_SRC_PATH)/encoder \
                       -I$(COMMON_SRC_PATH)/vdec/stream \
                       -I$(COMMON_SRC_PATH)/vdec/drv \
                       -I$(COMMON_SRC_PATH)/utils \
                       -I$(COMMON_SRC_PATH)/utils/yuv \
                       -I$(COMMON_SRC_PATH)/linkage \
                       -I$(COMMON_SRC_PATH)/log \
                       -I$(COMMON_SRC_PATH)/stage \
                       -I$(COMMON_SRC_PATH)/vo \
                       -I$(COMMON_SRC_PATH)/pool \
                       -I$(COMMON_SRC_PATH)/encoder\
                       -I$(COMMON_SRC_PATH)/mp4enc \
                       -I$(COMMON_SRC_PATH)/config/ini \
                       -I$(COMMON_SRC_PATH)/option_helper \
                       -I$(THIRD_PARTY_PATH)/ax/arm64/include \
                       -I$(THIRD_PARTY_PATH)/ffmpeg/arm64/include \
                       -I$(THIRD_PARTY_PATH)/openssl/arm64/include \
                       -I$(THIRD_PARTY_PATH)/mp4/arm64/include \
                       -I$(THIRD_PARTY_PATH)/live/arm64/include/BasicUsageEnvironment \
                       -I$(THIRD_PARTY_PATH)/live/arm64/include/groupsock \
                       -I$(THIRD_PARTY_PATH)/live/arm64/include/liveMedia \
                       -I$(THIRD_PARTY_PATH)/live/arm64/include/UsageEnvironment \
                       -I$(THIRD_PARTY_PATH)/rtc/arm64/include \
                       -I$(THIRD_PARTY_PATH)/sqlite3/arm64/include \
                       -I$(THIRD_PARTY_PATH)/jsoncpp/arm64/include \
                       -I$(THIRD_PARTY_PATH)/opencv/arm64/include/opencv4

 OBJS               := $(SRCS:%.c=$(OUTPUT)/%.o)
 CPPOBJS            := $(SRCCPPS:%.cpp=$(OUTPUT)/%.o)

 DEPS               := $(OBJS:%.o=%.d)
 CPPDEPS            := $(CPPOBJS:%.o=%.d)

# exec
TARGET              := $(TARGET_OUT_PATH)/$(MOD_NAME)

# build flags
CPPFLAGS            := --std=c++11
CFLAGS              := $(CPPFLAGS) -Wall -Wl,-rpath-link=$(THIRD_PARTY_PATH)/ax/arm64/lib:$(THIRD_PARTY_PATH)/ffmpeg/arm64/lib:-L$(THIRD_PARTY_PATH)/openssl/arm64/lib:-L$(THIRD_PARTY_PATH)/mp4/arm64/lib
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
CLIB                += -L$(THIRD_PARTY_PATH)/ax/arm64/lib -lax_sys -lax_vdec -lax_ivps -lax_venc -lax_engine -lax_skel -lax_vo
CLIB                += -L$(THIRD_PARTY_PATH)/drm/arm64/lib -ldrm
CLIB                += -L$(THIRD_PARTY_PATH)/ffmpeg/arm64/lib -lavcodec -lavutil -lavformat
CLIB                += -L$(THIRD_PARTY_PATH)/openssl/arm64/lib -lssl -lcrypto
CLIB                += -L$(THIRD_PARTY_PATH)/opencv/arm64/lib -lssl -lcrypto
CLIB                += -L$(THIRD_PARTY_PATH)/mp4/arm64/lib -l:libmp4.a
CLIB                += -L$(THIRD_PARTY_PATH)/libexif/arm64/lib -lexif
CLIB                += -L$(THIRD_PARTY_PATH)/live/arm64/lib -lliveMedia -lgroupsock -lBasicUsageEnvironment -lUsageEnvironment
CLIB                += -L$(THIRD_PARTY_PATH)/rtc/arm64/lib -lloongrtcsdk
CLIB                += -L$(THIRD_PARTY_PATH)/sqlite3/arm64/lib -lsqlite3
CLIB                += -L$(THIRD_PARTY_PATH)/jsoncpp/arm64/lib -ljsoncpp

# OpenCV
CLIB += -L$(THIRD_PARTY_PATH)/opencv/arm64/lib
CLIB += -L$(THIRD_PARTY_PATH)/opencv/arm64/lib/opencv4/3rdparty/
CLIB += -lopencv_core -ldl -lm -lpthread -lrt -ltegra_hal -lzlib -littnotify -ltegra_hal
CLIB += -lopencv_imgproc -lopencv_core -ldl -lm -lpthread -lrt -ltegra_hal
CLIB += -lopencv_imgcodecs -lopencv_core -lopencv_imgproc -ldl -lm -lpthread -lrt -ltegra_hal -llibjpeg-turbo -llibwebp -llibpng -llibtiff -llibopenjp2  -lzlib

# install
INSTALL_DIR         := $(ROOTFS_TARGET_PATH)/bin/aibox
INSTALL_TARGET      := $(TARGET)
INSTALL_TARGET      += $(DEMO_BIN_PATH)/*

# lib
MOD_TARGET_PATH     := $(ROOTFS_TARGET_PATH)/bin/aibox
INSTALL_LIB         := $(THIRD_PARTY_PATH)/rtc/arm64/lib/libloongrtcsdk.so
INSTALL_LIB         += $(THIRD_PARTY_PATH)/sqlite3/arm64/lib/libsqlite3.so

# link
LINK = $(CC)

include $(HOME_PATH)/build/rules.mak

