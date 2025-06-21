#include "option_helper.h"

#include "common_utils.hpp"

AX_BOOL OptionHelper::InitOnce() {
    string strConfigDir = CommonUtils::GetPPLConfigDir();
    if (strConfigDir.empty()) {
        return AX_FALSE;
    }

    string strConfigFile = strConfigDir + "/options.ini";

    return m_iniWrapper.Load(strConfigFile);
}

string OptionHelper::GetValue(const string strKey) {
    return m_iniWrapper.GetStringValue("options", strKey, "");
}

AX_U8 OptionHelper::GetRotation() {
    string strVal = GetValue("Rotation");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_F32 OptionHelper::GetVencOutBuffRatio() {
    string strVal = GetValue("WebVencFrmSizeRatio");
    if (!strVal.empty()) {
        return atof(strVal.c_str());
    }

    return 0;
}

AX_U8 OptionHelper::GetVencOutBuffCount() {
    string strVal = GetValue("WebVencFrmSizeCount");
    if (!strVal.empty()) {
        return atof(strVal.c_str());
    }

    return 0;
}

AX_F32 OptionHelper::GetJencOutBuffRatio() {
    string strVal = GetValue("WebJencFrmSizeRatio");
    if (!strVal.empty()) {
        return atof(strVal.c_str());
    }

    return 0;
}

AX_U8 OptionHelper::GetJencOutBuffCount() {
    string strVal = GetValue("WebJencFrmSizeCount");
    if (!strVal.empty()) {
        return atof(strVal.c_str());
    }

    return 0;
}

AX_U32 OptionHelper::GetAencOutFrmSize() {
    string strVal = GetValue("WebAencFrmSize");
    if (!strVal.empty()) {
        return atof(strVal.c_str());
    }

    return 8192;
}

AX_U8 OptionHelper::GetAencOutFrmCount() {
    string strVal = GetValue("WebAencFrmCount");
    if (!strVal.empty()) {
        return atof(strVal.c_str());
    }

    return 0;
}

AX_U32 OptionHelper::GetRTSPMaxFrmSize() {
    string strVal = GetValue("RTSPMaxFrmSize");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_U8 OptionHelper::GetRTSPMaxFrmCount() {
    string strVal = GetValue("RTSPMaxFrmCount");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_S32 OptionHelper::GetNpuMode() {
    string strVal = GetValue("NpuMode");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_BOOL OptionHelper::IsEnableOSD() {
    string strVal = GetValue("EnableOSD");
    AX_U32 ret = 0;
    if (!strVal.empty()) {
        ret = atoi(strVal.c_str());
    }
    return ret ? AX_TRUE : AX_FALSE;
}

AX_BOOL OptionHelper::IsEnableVideoRecord() {
    string strVal = GetValue("EnableVideoRecord");
    AX_U32 ret = 0;
    if (!strVal.empty()) {
        ret = atoi(strVal.c_str());
    }
    return ret ? AX_TRUE : AX_FALSE;
}

string OptionHelper::GetVideoSavedPath() {
    return GetValue("VideoRecordSavedPath");
}

AX_U32 OptionHelper::GetVideoMaxRecordNum() {
    string strVal = GetValue("VideoMaxRecordNum");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_U32 OptionHelper::GetVideoMaxRecordSize() {
    string strVal = GetValue("VideoMaxFileSize");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_BOOL OptionHelper::IsVideoRecordLoop() {
    string strVal = GetValue("VideoRecordLoop");
    AX_U32 ret = 0;
    if (!strVal.empty()) {
        ret = atoi(strVal.c_str());
    }
    return ret ? AX_TRUE : AX_FALSE;
}

AX_U32 OptionHelper::GetSLTRunTime() {
    string strVal = GetValue("RunTime");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_U32 OptionHelper::GetSLTFpsCheckFreq() {
    string strVal = GetValue("FPSCheckFreq");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_U32 OptionHelper::GetSLTFpsDiff() {
    string strVal = GetValue("FPSDiff");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }

    return 0;
}

AX_U32 OptionHelper::GetSetVencThreadNum() {
    string strVal = GetValue("SetVencThreadNum");
    if (!strVal.empty()) {
        return atoi(strVal.c_str());
    }
    return 1;
}

AX_BOOL OptionHelper::IsEnableWebServerStatusCheck() {
	string strVal = GetValue("WebServerStatusCheck");
    AX_U32 ret = 0;
    if (!strVal.empty()) {
        ret = atoi(strVal.c_str());
    }
    return ret ? AX_TRUE : AX_FALSE;
}

std::string OptionHelper::GetTriggerPicPath(AX_VOID) {
    return GetValue("TriggerPicPath");
}

AX_BOOL OptionHelper::ISEnableTriggerPicStore(AX_VOID) {
    string strVal = GetValue("EnableTriggerPicStore");
    AX_U32 ret = 0;
    if (!strVal.empty()) {
        ret = atoi(strVal.c_str());
    }
    return ret ? AX_TRUE : AX_FALSE;
}

AX_BOOL OptionHelper::IsEnableAFTest() {
    string strVal = GetValue("EnableAFTest");
    AX_U32 ret = 0;
    if (!strVal.empty()) {
        ret = atoi(strVal.c_str());
    }
    return ret ? AX_TRUE : AX_FALSE;
}
