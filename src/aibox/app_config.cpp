#include "app_config.hpp"

#include "GlobalDef.h"
#include "ax_global_type.h"
#include "ax_venc_rc.h"

#include <unistd.h>

std::string AppConfig::GetExecPath(AX_VOID) {
    std::string strPath;
    AX_CHAR szPath[260] = {0};
    ssize_t sz = readlink("/proc/self/exe", szPath, sizeof(szPath));
    if (sz <= 0) {
        strPath = "./";
    } else {
        strPath = szPath;
        strPath = strPath.substr(0, strPath.rfind('/') + 1);
    }

    return strPath;
}

AX_BOOL AppConfig::Init(AX_VOID) {
    std::string strIniPath = GetExecPath() + "host.conf";
    if (!m_IniHost.Load(strIniPath)) {
        return AX_FALSE;
    }

    strIniPath = GetExecPath() + "device.conf";
    if (!m_IniDevice.Load(strIniPath)) {
        return AX_FALSE;
    }

    return AX_TRUE;
}

STREAM_CONFIG_T AppConfig::GetStreamConfig(AX_VOID) {
    STREAM_CONFIG_T conf;
    const AX_CHAR *SECT = "STREAM";

    conf.nMaxGrpW = m_IniHost.GetIntValue(SECT, "max width", 1920);
    conf.nMaxGrpH = m_IniHost.GetIntValue(SECT, "max height", 1080);
    for (AX_U32 i = 0; i < 3; ++i) {
        AX_CHAR szKey[32];
        sprintf(szKey, "chn%d depth", i);
        conf.nChnDepth[i] = m_IniHost.GetIntValue(SECT, szKey, 8);
    }
    conf.nFrmDelay = m_IniHost.GetIntValue(SECT, "frame delay", 0);
    conf.nInputMode = m_IniHost.GetIntValue(SECT, "input mode", 0);
    conf.nDefaultFps = m_IniHost.GetIntValue(SECT, "default fps", 30);

    conf.nUserPool = m_IniHost.GetIntValue(SECT, "user pool", 1);
    if (conf.nUserPool > 2) {
        conf.nUserPool = 1;
    }

    conf.nMaxStreamBufSize = m_IniHost.GetIntValue(SECT, "max stream buf size", 0x200000);

    AX_U32 nCount = m_IniHost.GetIntValue(SECT, "count", 1);
    conf.nDecodeGrps = m_IniHost.GetIntValue(SECT, "vdec count", 0);
    if (0 == conf.nDecodeGrps || conf.nDecodeGrps > nCount) {
        conf.nDecodeGrps = nCount;
    }

    return conf; /* RVO: optimized by compiler */
}

DISPVO_CONFIG_T AppConfig::GetDispVoConfig(AX_VOID) {
    DISPVO_CONFIG_T conf;
    const AX_CHAR *SECT = "DISPC";

    conf.nDevId = m_IniHost.GetIntValue(SECT, "dev", 0);
    conf.nHDMI = m_IniHost.GetIntValue(SECT, "HDMI", 8);
    conf.nLayerDepth = m_IniHost.GetIntValue(SECT, "layer depth", 3);
    /* if 0, vo using default tolerance, VO_LAYER_TOLERATION_DEF = 10*1000*1000 */
    conf.nTolerance = m_IniHost.GetIntValue(SECT, "tolerance", 0);
    conf.bShowLogo = (AX_BOOL)m_IniHost.GetIntValue(SECT, "show logo", 0);
    conf.bShowNoVideo = (AX_BOOL)m_IniHost.GetIntValue(SECT, "show no video", 1);
    conf.strResDirPath = GetExecPath() + "res";
    conf.strBmpPath = conf.strResDirPath + "/font.bmp";

    return conf; /* RVO: optimized by compiler */
}

VDEC_CONFIG_T AppConfig::GetVdecConfig(AX_VOID) {
    VDEC_CONFIG_T conf;
    const AX_CHAR *SECT = "VDEC";

    conf.eVideoType = (m_IniDevice.GetIntValue(SECT, "video type", 0) == 0 ? PT_H264 : PT_H265);
    conf.nOutputTarget = m_IniDevice.GetIntValue(SECT, "output target", 0);
    conf.nMaxGrpW = m_IniDevice.GetIntValue(SECT, "width", 1920);
    conf.nMaxGrpH = m_IniDevice.GetIntValue(SECT, "height", 1080);
    conf.bEnableReset = (AX_BOOL)m_IniDevice.GetIntValue(SECT, "enable reset", 0);
    for (AX_U32 i = 0; i < 3; ++i) {
        AX_CHAR szKey[32];
        sprintf(szKey, "chn%d depth", i);
        conf.nChnDepth[i] = m_IniDevice.GetIntValue(SECT, szKey, 8);
    }
    conf.nDefaultFps = m_IniDevice.GetIntValue(SECT, "fps", 30);
    conf.nInputMode = m_IniDevice.GetIntValue(SECT, "input mode", 0);

    conf.nUserPool = m_IniDevice.GetIntValue(SECT, "user pool", 1);
    if (conf.nUserPool > 2) {
        conf.nUserPool = 1;
    }

    conf.nMaxStreamBufSize = m_IniDevice.GetIntValue(SECT, "max stream buf size", 0x200000);
    AX_U32 nCount = m_IniDevice.GetIntValue(SECT, "count", 32);
    conf.nDecodeGrps = m_IniDevice.GetIntValue(SECT, "vdec count", 0);
    if (0 == conf.nDecodeGrps || conf.nDecodeGrps > nCount) {
        conf.nDecodeGrps = nCount;
    }

    return conf; /* RVO: optimized by compiler */
}

DETECT_CONFIG_T AppConfig::GetDetectConfig(AX_VOID) {
    DETECT_CONFIG_T conf;
    const AX_CHAR *SECT = "DETECT";

    conf.bEnable = (AX_BOOL)m_IniDevice.GetIntValue(SECT, "enable", 0);
    conf.bEnableSimulator = (AX_BOOL)m_IniDevice.GetIntValue(SECT, "enable simulator", 0);
    conf.nW = m_IniDevice.GetIntValue(SECT, "width", 960);
    conf.nH = m_IniDevice.GetIntValue(SECT, "height", 640);
    conf.nSkipRate = m_IniDevice.GetIntValue(SECT, "skip rate", 1);
    conf.nDepth = m_IniDevice.GetIntValue(SECT, "fifo depth", 1);

    return conf; /* RVO: optimized by compiler */
}

CAPTURE_CONFIG_T AppConfig::GetCaptureConfig(AX_VOID) {
    CAPTURE_CONFIG_T conf;
    const AX_CHAR *SECT = "CAPTURE";

    conf.bEnable = (AX_BOOL)m_IniDevice.GetIntValue(SECT, "enable", 0);
    conf.nSkipFrm = (AX_BOOL)m_IniDevice.GetIntValue(SECT, "skip frm", 10000);

    return conf; /* RVO: optimized by compiler */
}
