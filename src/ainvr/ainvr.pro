QT += core gui widgets network

CONFIG += c++14

TARGET = ainvr
TEMPLATE = app
ASAN = $$(asan)

HOME_PATH        = ../..
THIRD_PARTY_PATH = $$HOME_PATH/third_party
MSP_OUT_PATH     = $$THIRD_PARTY_PATH/ax/arm64
DRM_PATH         = $$THIRD_PARTY_PATH/drm/arm64/lib
APP_SRC_DIR      = $$HOME_PATH/src/ainvr

GUI_DIR     = gui
GUI_SRC_DIR = $$GUI_DIR/ui
GUI_RES_DIR = $$GUI_DIR/res
HAL_DIR     = hal
HAL_SRC_DIR = $$HAL_DIR
FRM_DIR     = frm
FRM_SRC_DIR = $$FRM_DIR
CFG_DIR     = cfg
CFG_SRC_DIR = $$CFG_DIR

DEPENDPATH  += $$THIRD_PARTY_PATH/ax/arm64/lib
DEPENDPATH  += $$THIRD_PARTY_PATH/ffmpeg/arm64/lib
DEPENDPATH  += $$THIRD_PARTY_PATH/openssl/arm64/lib

INCLUDEPATH += $$THIRD_PARTY_PATH/ax/arm64/include
INCLUDEPATH += $$THIRD_PARTY_PATH/ffmpeg/arm64/include
INCLUDEPATH += $$THIRD_PARTY_PATH/openssl/arm64/include
INCLUDEPATH += $$THIRD_PARTY_PATH/cmdline
INCLUDEPATH += $$THIRD_PARTY_PATH/live/arm64/include/BasicUsageEnvironment
INCLUDEPATH += $$THIRD_PARTY_PATH/live/arm64/include/groupsock
INCLUDEPATH += $$THIRD_PARTY_PATH/live/arm64/include/liveMedia
INCLUDEPATH += $$THIRD_PARTY_PATH/live/arm64/include/UsageEnvironment

INCLUDEPATH += $$HOME_PATH/src/common/config/ini
INCLUDEPATH += $$HOME_PATH/src/common/config/json
INCLUDEPATH += $$HOME_PATH/src/common/header
INCLUDEPATH += $$HOME_PATH/src/common/log
INCLUDEPATH += $$HOME_PATH/src/common/utils
INCLUDEPATH += $$HOME_PATH/src/common/pool
INCLUDEPATH += $$HOME_PATH/src/common/rtsp
INCLUDEPATH += $$HOME_PATH/src/common/vdec/stream
INCLUDEPATH += $$GUI_SRC_DIR
INCLUDEPATH += $$HAL_SRC_DIR
INCLUDEPATH += $$FRM_SRC_DIR
INCLUDEPATH += $$CFG_SRC_DIR

# 修复pkg-config命令格式
QMAKE_CFLAGS = `pkg-config --cflags`
QMAKE_LFLAGS += -Wl,-rpath-link=$$THIRD_PARTY_PATH/ffmpeg/arm64/lib

equals(ASAN, yes) {
    QMAKE_CFLAGS += -fsanitize=leak
    QMAKE_CFLAGS += -fsanitize=address
    QMAKE_CFLAGS += -fno-omit-frame-pointer
}

QMAKE_CXXFLAGS = $$QMAKE_CFLAGS

equals(ASAN, yes) {
    QMAKE_LFLAGS += -fsanitize=leak
    QMAKE_LFLAGS += -fsanitize=address
    QMAKE_LFLAGS += -fno-omit-frame-pointer
}

LIBS += -L$$MSP_OUT_PATH/lib
LIBS += -lax_sys
LIBS += -lax_vdec
LIBS += -lax_venc
LIBS += -lax_ivps
LIBS += -lax_interpreter
LIBS += -lax_engine
LIBS += -lax_skel
LIBS += -lax_vo
LIBS += -L$$THIRD_PARTY_PATH/libexif/arm64/lib -lexif
LIBS += -L$$THIRD_PARTY_PATH/drm/arm64/lib -ldrm
LIBS += -L$$THIRD_PARTY_PATH/ffmpeg/arm64/lib -lavcodec -lavutil -lavformat -lswresample
LIBS += -L$$THIRD_PARTY_PATH/openssl/arm64/lib -lssl -lcrypto

CONFIG(debug, debug|release) {
    LIBS += -L$$THIRD_PARTY_PATH/live/arm64/lib -lliveMedia -lgroupsock -lBasicUsageEnvironment -lUsageEnvironment
    DESTDIR = build/debug
}
CONFIG(release, debug|release) {
    LIBS += -L$$THIRD_PARTY_PATH/live/arm64/lib -lliveMedia -lgroupsock -lBasicUsageEnvironment -lUsageEnvironment
    DESTDIR = build/release
}

RESOURCES  += $$GUI_RES_DIR/src.qrc
OBJECTS_DIR = $$DESTDIR/.obj
MOC_DIR     = $$DESTDIR/.moc
RCC_DIR     = $$DESTDIR/.qrc
UI_DIR      = $$DESTDIR/.u
OBJECTS_DIR = $$DESTDIR/.obj

# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES  += main.cpp

# GUI
SOURCES  += \
    $$GUI_SRC_DIR/utils/*.cpp \
    $$GUI_SRC_DIR/nvrmainwindow.cpp \
    $$GUI_SRC_DIR/preview/PreviewLeftToolbar.cpp \
    $$GUI_SRC_DIR/preview/PreviewTopToolbar.cpp \
    $$GUI_SRC_DIR/preview/PreviewPip.cpp \
    $$GUI_SRC_DIR/preview/PreviewMain.cpp \
    $$GUI_SRC_DIR/playback/PlaybackLeftToolbar.cpp \
    $$GUI_SRC_DIR/playback/PlaybackTopToolbar.cpp \
    $$GUI_SRC_DIR/playback/PlaybackMain.cpp \
    $$GUI_SRC_DIR/playback/PlaybackTimeLine.cpp \
    $$GUI_SRC_DIR/playback/PlaybackCtrl.cpp \
    $$GUI_SRC_DIR/round/RoundPatrolMain.cpp \
    $$GUI_SRC_DIR/settings/SettingsLeftToolbar.cpp \
    $$GUI_SRC_DIR/settings/SettingsTopToolbar.cpp \
    $$GUI_SRC_DIR/settings/SettingsMain.cpp \
    $$GUI_SRC_DIR/settings/DlgDevInfo.cpp \
    $$GUI_SRC_DIR/settings/SettingPageSystem.cpp \
    $$GUI_SRC_DIR/settings/SettingPageNetwork.cpp \
    $$GUI_SRC_DIR/settings/SettingPageDevList.cpp \
    $$GUI_SRC_DIR/settings/SettingPageStorage.cpp \
    $$GUI_SRC_DIR/settings/SettingPageRoundPatrol.cpp \
    $$GUI_SRC_DIR/test_suite/*.cpp

# HAL
SOURCES  += \
    $$HOME_PATH/src/common/log/*.cpp \
    $$HOME_PATH/src/common/config/ini/*.cpp \
    $$HOME_PATH/src/common/utils/fpsctrl.cpp \
    $$HOME_PATH/src/common/utils/DiskHelper.cpp \
    $$HOME_PATH/src/common/utils/ElapsedTimer.cpp \
    $$HOME_PATH/src/common/utils/ping4.cpp \
    $$HOME_PATH/src/common/utils/SpsParser.cpp \
    $$HOME_PATH/src/common/rtsp/AXRTSPClient.cpp \
    $$HAL_SRC_DIR/linker.cpp \
    $$HAL_SRC_DIR/vo.cpp \
    $$HAL_SRC_DIR/vdec.cpp \
    $$HAL_SRC_DIR/venc.cpp \
    $$HAL_SRC_DIR/VideoEncoderEx.cpp \
    $$HAL_SRC_DIR/ivps.cpp \
    $$HAL_SRC_DIR/istream.cpp \
    $$HAL_SRC_DIR/ffmpegstream.cpp \
    $$HAL_SRC_DIR/rtspstream.cpp \
    $$HAL_SRC_DIR/rtspdamon.cpp \
    $$HAL_SRC_DIR/region.cpp \
    $$HAL_SRC_DIR/detector.cpp \
    $$HAL_SRC_DIR/datastream_record.cpp \
    $$HAL_SRC_DIR/datastream_play.cpp \
    $$HAL_SRC_DIR/datastreamfile.cpp \
    $$HAL_SRC_DIR/datastreamIndFile.cpp \
    $$HAL_SRC_DIR/framebufferPaint.cpp \
    $$HAL_SRC_DIR/hdmiEvent.cpp \
    $$HAL_SRC_DIR/streamContainer.cpp \
    $$HAL_SRC_DIR/streamTransfer.cpp

# CFG
SOURCES  += \
    $$CFG_SRC_DIR/*.cpp \

# FRM
SOURCES  += \
    $$FRM_SRC_DIR/*.cpp \

HEADERS  += \
    $$GUI_SRC_DIR/global/UiGlobalDef.h \
    $$GUI_SRC_DIR/utils/*.h \
    $$GUI_SRC_DIR/nvrmainwindow.h \
    $$GUI_SRC_DIR/preview/PreviewLeftToolbar.h \
    $$GUI_SRC_DIR/preview/PreviewTopToolbar.h \
    $$GUI_SRC_DIR/preview/PreviewPip.h \
    $$GUI_SRC_DIR/preview/PreviewMain.h \
    $$GUI_SRC_DIR/playback/PlaybackLeftToolbar.h \
    $$GUI_SRC_DIR/playback/PlaybackTopToolbar.h \
    $$GUI_SRC_DIR/playback/PlaybackMain.h \
    $$GUI_SRC_DIR/playback/PlaybackTimeLine.h \
    $$GUI_SRC_DIR/playback/PlaybackCtrl.h \
    $$GUI_SRC_DIR/round/RoundPatrolMain.h \
    $$GUI_SRC_DIR/settings/SettingsLeftToolbar.h \
    $$GUI_SRC_DIR/settings/SettingsTopToolbar.h \
    $$GUI_SRC_DIR/settings/SettingsMain.h \
    $$GUI_SRC_DIR/settings/DlgDevInfo.h \
    $$GUI_SRC_DIR/settings/SettingPageSystem.h \
    $$GUI_SRC_DIR/settings/SettingPageNetwork.h \
    $$GUI_SRC_DIR/settings/SettingPageDevList.h \
    $$GUI_SRC_DIR/settings/SettingPageStorage.h \
    $$GUI_SRC_DIR/settings/SettingPageRoundPatrol.h \
    $$GUI_SRC_DIR/test_suite/*.hpp

FORMS  += \
    $$GUI_SRC_DIR/nvrmainwindow.ui \
    $$GUI_SRC_DIR/preview/PreviewLeftToolbar.ui \
    $$GUI_SRC_DIR/preview/PreviewTopToolbar.ui \
    $$GUI_SRC_DIR/preview/PreviewPip.ui \
    $$GUI_SRC_DIR/preview/PreviewMain.ui \
    $$GUI_SRC_DIR/playback/PlaybackLeftToolbar.ui \
    $$GUI_SRC_DIR/playback/PlaybackTopToolbar.ui \
    $$GUI_SRC_DIR/playback/PlaybackMain.ui \
    $$GUI_SRC_DIR/playback/PlaybackTimeLine.ui \
    $$GUI_SRC_DIR/playback/PlaybackCtrl.ui \
    $$GUI_SRC_DIR/round/RoundPatrolMain.ui \
    $$GUI_SRC_DIR/settings/SettingsLeftToolbar.ui \
    $$GUI_SRC_DIR/settings/SettingsTopToolbar.ui \
    $$GUI_SRC_DIR/settings/SettingsMain.ui \
    $$GUI_SRC_DIR/settings/DlgDevInfo.ui \
    $$GUI_SRC_DIR/settings/SettingPageSystem.ui \
    $$GUI_SRC_DIR/settings/SettingPageNetwork.ui \
    $$GUI_SRC_DIR/settings/SettingPageDevList.ui \
    $$GUI_SRC_DIR/settings/SettingPageStorage.ui \
    $$GUI_SRC_DIR/settings/SettingPageRoundPatrol.ui


