#ifndef _AX650N_AIBOX_COMPONENT_UTILS_OPTIONHELPER_H_
#define _AX650N_AIBOX_COMPONENT_UTILS_OPTIONHELPER_H_

#include "ax_singleton.h"
#include "ini_wrapper.hpp"

#include <string>

/**
 * Load configuration
 */
class OptionHelper final : public AXSingleton<OptionHelper> {
    friend class AXSingleton<OptionHelper>;

public:
    AX_U8 GetRotation();
    AX_F32 GetVencOutBuffRatio();
    AX_U8 GetVencOutBuffCount();
    AX_F32 GetJencOutBuffRatio();
    AX_U8 GetJencOutBuffCount();
    AX_U32 GetAencOutFrmSize();
    AX_U8 GetAencOutFrmCount();
    AX_U32 GetRTSPMaxFrmSize();
    AX_U8 GetRTSPMaxFrmCount();
    AX_S32 GetNpuMode();
    AX_BOOL IsEnableOSD();
    AX_BOOL IsEnableVideoRecord();
    AX_BOOL IsVideoRecordLoop();
    std::string GetVideoSavedPath();
    AX_U32 GetVideoMaxRecordNum();
    AX_U32 GetVideoMaxRecordSize();
    /* SLT functions */
    AX_U32 GetSLTRunTime();
    AX_U32 GetSLTFpsCheckFreq();
    AX_U32 GetSLTFpsDiff();

    AX_U32 GetSetVencThreadNum();

    AX_BOOL IsEnableWebServerStatusCheck();

    std::string GetTriggerPicPath(AX_VOID);
    AX_BOOL ISEnableTriggerPicStore(AX_VOID);

    AX_BOOL IsEnableAFTest();
private:
    OptionHelper(AX_VOID) = default;
    ~OptionHelper(AX_VOID) = default;

    AX_BOOL InitOnce() override;

    std::string GetValue(const string strKey);

private:
    IniWrapper m_iniWrapper;
};

#endif // _AX650N_AIBOX_COMPONENT_UTILS_OPTIONHELPER_H_
