#include "box_app_sys.hpp"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "AXPoolManager.hpp"
#include "AppLogApi.h"
#include "box_config.hpp"
#include "arraysize.h"
#include "ax_engine_api.h"
#include "ax_ivps_api.h"
#include "ax_sys_api.h"
#include "ax_vdec_api.h"
#include "ax_venc_api.h"
#include "ax_vo_api.h"
#include "ax_skel_api.h"

using namespace std;
using namespace boxconf;

AX_BOOL CBoxAppSys::Init(const BOX_APP_SYS_ATTR_T& stAttr) {
    if (0 == stAttr.nMaxGrp) {
        LOG_E("%s: 0 grp", __func__);
        return AX_FALSE;
    } else {
        m_strAttr = stAttr;
    }

    if (!InitSysMods()) {
        DeInitAppLog();
        return AX_FALSE;
    }

    LOG_C("============== APP(APP Ver: %s, SDK Ver: %s) Started %s %s ==============\n", APP_BUILD_VERSION, GetSdkVersion().c_str(),
          __DATE__, __TIME__);
    return AX_TRUE;
}

AX_BOOL CBoxAppSys::DeInit(AX_VOID) {
    if (!DeInitSysMods()) {
        return AX_FALSE;
    }

    LOG_C("============== APP(APP Ver: %s, SDK Ver: %s) Exited %s %s ==============\n", APP_BUILD_VERSION, GetSdkVersion().c_str(),
          __DATE__, __TIME__);

    return AX_TRUE;
}

AX_BOOL CBoxAppSys::InitAppLog(const string& strAppName) {
    APP_LOG_ATTR_T stAttr;
    memset(&stAttr, 0, sizeof(stAttr));
    stAttr.nTarget = APP_LOG_TARGET_STDOUT;
#if defined(__SLT__)
    stAttr.nLv = APP_LOG_ERROR;
#else
    stAttr.nLv = APP_LOG_WARN;
#endif
    strncpy(stAttr.szAppName, strAppName.c_str(), arraysize(stAttr.szAppName) - 1);

    AX_CHAR* env1 = getenv("APP_LOG_TARGET");
    if (env1) {
        stAttr.nTarget = atoi(env1);
    }

    AX_CHAR* env2 = getenv("APP_LOG_LEVEL");
    if (env2) {
        stAttr.nLv = atoi(env2);
    }

    return (0 == AX_APP_Log_Init(&stAttr)) ? AX_TRUE : AX_FALSE;
}

AX_BOOL CBoxAppSys::DeInitAppLog(AX_VOID) {
    AX_APP_Log_DeInit();
    return AX_TRUE;
}

AX_BOOL CBoxAppSys::InitSysMods(AX_VOID) {
    m_arrMods.clear();
    m_arrMods.reserve(8);
    m_arrMods.push_back({AX_FALSE, "SYS", bind(&CBoxAppSys::APP_SYS_Init, this), bind(&CBoxAppSys::APP_SYS_DeInit, this)});
    m_arrMods.push_back({AX_FALSE, "VDEC", bind(&CBoxAppSys::APP_VDEC_Init, this), AX_VDEC_Deinit});
    m_arrMods.push_back({AX_FALSE, "VENC", bind(&CBoxAppSys::APP_VENC_Init, this), AX_VENC_Deinit});
    m_arrMods.push_back({AX_FALSE, "IVPS", AX_IVPS_Init, AX_IVPS_Deinit});

#ifndef __DUMMY_VO__
    m_arrMods.push_back({AX_FALSE, "DISP", AX_VO_Init, AX_VO_Deinit});
#endif
    m_arrMods.push_back({AX_FALSE, "NPU", bind(&CBoxAppSys::APP_NPU_Init, this), bind(&CBoxAppSys::APP_NPU_DeInit, this)});
    m_arrMods.push_back({AX_FALSE, "SKEL", bind(&CBoxAppSys::APP_SKEL_Init, this), bind(&CBoxAppSys::APP_SKEL_DeInit, this)});

    for (auto& m : m_arrMods) {
        AX_S32 ret = m.Init();
        if (0 != ret) {
            LOG_E("%s: init module %s fail, ret = 0x%x", __func__, m.strName.c_str(), ret);
            return AX_FALSE;
        } else {
            m.bInited = AX_TRUE;
        }
    }

    return AX_TRUE;
}

AX_BOOL CBoxAppSys::DeInitSysMods(AX_VOID) {
    const auto nSize = m_arrMods.size();
    if (0 == nSize) {
        return AX_TRUE;
    }

    for (AX_S32 i = (AX_S32)(nSize - 1); i >= 0; --i) {
        if (m_arrMods[i].bInited) {
            AX_S32 ret = m_arrMods[i].DeInit();
            if (0 != ret) {
                LOG_E("%s: deinit module %s fail, ret = 0x%x", __func__, m_arrMods[i].strName.c_str(), ret);
                return AX_FALSE;
            }

            m_arrMods[i].bInited = AX_FALSE;
        }
    }

    m_arrMods.clear();
    return AX_TRUE;
}

AX_S32 CBoxAppSys::APP_VDEC_Init(AX_VOID) {
    AX_VDEC_MOD_ATTR_T stModAttr;
    memset(&stModAttr, 0, sizeof(stModAttr));
    stModAttr.u32MaxGroupCount = m_strAttr.nMaxGrp;
    stModAttr.enDecModule = AX_ENABLE_ONLY_VDEC;
    AX_S32 ret = AX_VDEC_Init(&stModAttr);
    if (0 != ret) {
        LOG_E("%s: AX_VDEC_Init() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    return 0;
}

AX_S32 CBoxAppSys::APP_VENC_Init(AX_VOID) {
    AX_VENC_MOD_ATTR_T stModAttr;
    memset(&stModAttr, 0, sizeof(stModAttr));
    stModAttr.enVencType = AX_VENC_MULTI_ENCODER;
    stModAttr.stModThdAttr.bExplicitSched = AX_FALSE;
    stModAttr.stModThdAttr.u32TotalThreadNum = 2;
    AX_S32 ret = AX_VENC_Init(&stModAttr);
    if (0 != ret) {
        LOG_E("%s: AX_VENC_Init() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    return 0;
}

AX_S32 CBoxAppSys::APP_SYS_Init(AX_VOID) {
    AX_S32 ret = AX_SYS_Init();
    if (0 != ret) {
        LOG_E("%s: AX_SYS_Init() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    AX_APP_Log_SetSysModuleInited(AX_TRUE);

    ret = AX_POOL_Exit();
    if (0 != ret) {
        LOG_E("%s: AX_POOL_Exit() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    return 0;
}

AX_S32 CBoxAppSys::APP_SYS_DeInit(AX_VOID) {
    AX_S32 ret = AX_SUCCESS;

    if (!CAXPoolManager::GetInstance()->DestoryAllPools()) {
        return -1;
    }

    AX_APP_Log_SetSysModuleInited(AX_FALSE);

    ret = AX_SYS_Deinit();
    if (0 != ret) {
        LOG_E("%s: AX_SYS_Deinit() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    return 0;
}

AX_S32 CBoxAppSys::APP_NPU_Init(AX_VOID) {
    AX_ENGINE_NPU_ATTR_T stAttr;
    memset(&stAttr, 0, sizeof(stAttr));
    stAttr.eHardMode = AX_ENGINE_VIRTUAL_NPU_DISABLE;
    AX_S32 ret = AX_ENGINE_Init(&stAttr);
    if (0 != ret) {
        LOG_E("%s: AX_ENGINE_Init() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    return 0;
}

AX_S32 CBoxAppSys::APP_NPU_DeInit(AX_VOID) {
    AX_S32 ret = AX_ENGINE_Deinit();
    if (0 != ret) {
        LOG_E("%s: AX_ENGINE_Deinit() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    return 0;
}

AX_S32 CBoxAppSys::APP_SKEL_Init(AX_VOID) {
    CBoxConfig *pConfig = CBoxConfig::GetInstance();
    DETECT_CONFIG_T detectConfig = pConfig->GetDetectConfig();
    AX_SKEL_INIT_PARAM_T stInit;
    memset(&stInit, 0, sizeof(stInit));
    stInit.pStrModelDeploymentPath = detectConfig.strModelPath.c_str();
    AX_S32 ret = AX_SKEL_Init(&stInit);
    if (0 != ret) {
        LOG_E("%s: AX_SKEL_Init fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    /* print SKEL version */
    const AX_SKEL_VERSION_INFO_T *pstVersion = NULL;
    ret = AX_SKEL_GetVersion(&pstVersion);
    if (0 != ret) {
        LOG_E("%s: AX_SKEL_GetVersion() fail, ret = 0x%x", __func__, ret);
    } else {
        if (pstVersion && pstVersion->pstrVersion) {
            LOG_I("SKEL version: %s", pstVersion->pstrVersion);
        }

        AX_SKEL_Release((AX_VOID *)pstVersion);
    }

    /* check whether has FHVP model or not */
    const AX_SKEL_CAPABILITY_T *pstCapability = NULL;
    ret = AX_SKEL_GetCapability(&pstCapability);
    if (0 != ret) {
        LOG_E("%s: AX_SKEL_GetCapability() fail, ret = 0x%x", __func__, ret);
        return ret;
    } else {
        AX_BOOL bFHVP{AX_FALSE};
        if (pstCapability && 0 == pstCapability->nPPLConfigSize) {
            LOG_E("%s: SKEL model has 0 PPL", __func__);
        } else {
            for (AX_U32 i = 0; i < pstCapability->nPPLConfigSize; ++i) {
                if (AX_SKEL_PPL_HVCFP == pstCapability->pstPPLConfig[i].ePPL) {
                    bFHVP = AX_TRUE;
                    break;
                }
            }
        }

        AX_SKEL_Release((AX_VOID *)pstCapability);
        if (!bFHVP) {
            LOG_E("%s: SKEL not found FHVP model", __func__);
            return -1;
        }
    }

    return 0;
}

AX_S32 CBoxAppSys::APP_SKEL_DeInit(AX_VOID) {
    AX_S32 ret = AX_SKEL_DeInit();
    if (0 != ret) {
        LOG_E("%s: AX_SKEL_DeInit() fail, ret = 0x%x", __func__, ret);
        return ret;
    }

    return 0;
}

string CBoxAppSys::GetSdkVersion(AX_VOID) {
    string strSdkVer{"Unknown"};
    if (FILE* fp = fopen("/proc/ax_proc/version", "r")) {
        constexpr AX_U32 SDK_VERSION_PREFIX_LEN = strlen("Ax_Version") + 1;
        AX_CHAR szSdkVer[64] = {0};
        fread(&szSdkVer[0], 64, 1, fp);
        fclose(fp);
        szSdkVer[strlen(szSdkVer) - 1] = 0;
        strSdkVer = szSdkVer + SDK_VERSION_PREFIX_LEN;
    }

    return strSdkVer;
}
