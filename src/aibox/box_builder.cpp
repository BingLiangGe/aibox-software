/**************************************************************************************************
 *
 * Copyright (c) 2019-2024 Axera Semiconductor Co., Ltd. All Rights Reserved.
 *
 * This source file is the property of Axera Semiconductor Co., Ltd. and
 * may not be copied or distributed in any isomorphic form without the prior
 * written consent of Axera Semiconductor Co., Ltd.
 *
 **************************************************************************************************/

#include "box_builder.hpp"

#include <fcntl.h>
#include <linux/fb.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>
#include <ctime>
#include <algorithm>
#include <ifaddrs.h>
#include "SysUtils.hpp"
#include "AXPoolManager.hpp"
#include "ElapsedTimer.hpp"
#include "AppLogApi.h"
#include "AXRtspObserver.h"
#include "AXRtspServer.h"
#include "detect_observer.hpp"
#include "DiskHelper.hpp"
#include "dispatch_observer.hpp"
#include "GlobalDef.h"
#include "StreamerFactory.hpp"
#include "vo_observer.hpp"
#include "make_unique.hpp"
#include "task_manager.hpp"
#include "CommonUtils.hpp"
#include "json.h"

#define TAG "AIBOX"
using namespace std;

#define VDEC_CHN0 0
#define VDEC_CHN1 1
#define VDEC_CHN2 2
#define DISPVO_CHN VDEC_CHN1
#define DETECT_CHN VDEC_CHN2

#define MAX_DECODE_STREAM_COUNT 16

#define AI_BOX_VERSION "1.0.1"

AX_BOOL CBoxBuilder::Init(AX_VOID) {
    m_sys.InitAppLog("BoxDemo");

    CBoxConfig *pConfig = CBoxConfig::GetInstance();
    if (!pConfig->Init()) {
        LOG_M_E(TAG, "%s: load box config file fail", __func__);
        return AX_FALSE;
    }

    /* [1]: Load configuration */
    STREAM_CONFIG_T streamConfig = pConfig->GetStreamConfig();
    DETECT_CONFIG_T detectConfig = pConfig->GetDetectConfig();
    DISPVO_CONFIG_T dispVoConfig = pConfig->GetDispVoConfig("DISPC");
    DISPVO_CONFIG_T dispVoConfig_1 = pConfig->GetDispVoConfig("DISPC1");
    if (dispVoConfig.bRecord && dispVoConfig.bOnlineMode) {
        dispVoConfig.bOnlineMode = AX_FALSE;
        LOG_M_C(TAG, ">>>>>>>>>>>>> recorder must set vo to offline mode <<<<<<<<<<<<<<");
    }

    /* [1]: Init webrtc */
    if (!InitWebrtc()) {
        return AX_FALSE;
    }

    /* [2]: Init database */
    if (!InitDatabase()) {
        return AX_FALSE;
    }

    /* [3]: Check env */
    m_currDeviceCount = m_mapTask.size();
    if (m_currDeviceCount >= MAX_VO_CHN_NUM) {
        m_currDeviceCount = (dispVoConfig.bShowLogo) ? (MAX_VO_CHN_NUM - 1) : MAX_VO_CHN_NUM;
        LOG_M_E(TAG, "%s: configured %d decoded videos, but %d videos are actived", __func__, streamConfig.nDecodeGrps, m_currDeviceCount);
        streamConfig.nDecodeGrps = m_currDeviceCount;
    }
    if (dispVoConfig.nDevId < 0) {
        LOG_M_E(TAG, "HDMI main device id invalid, please check [DISPC] of box.conf");
        return AX_FALSE;
    }
    if (!streamConfig.strSataPath.empty()) {
        if (!CheckDiskSpace(streamConfig)) {
            return AX_FALSE;
        }
    }

    /* [4]: Init system */
    BOX_APP_SYS_ATTR_T tSysAttr{.nMaxGrp = MAX_DECODE_STREAM_COUNT};
    if (!m_sys.Init(tSysAttr)) {
        return AX_FALSE;
    }

    /* [5]: Init streamers */
    if (!InitStreamer(streamConfig)) {
        return AX_FALSE;
    }

    /* [6]: Init display and observer */
    AX_U32 nVoChn = m_currDeviceCount;
    if (dispVoConfig_1.nDevId != -1 && dispVoConfig_1.nDispType == 1) {
        nVoChn = m_currDeviceCount / 2;
    }
    dispVoConfig.nChnDepth = detectConfig.nSkipRate;
    if (!InitDisplay(AX_DISPDEV_TYPE::PRIMARY, dispVoConfig, nVoChn)) {
        return AX_FALSE;
    } else {
        /* display recorder */
        if (dispVoConfig.bRecord) {
            if (!InitDispRecorder(dispVoConfig.strRecordPath, dispVoConfig.nMaxRecordSize, dispVoConfig.bRecordMuxer)) {
                return AX_FALSE;
            }
        }
    }
    dispVoConfig_1.nChnDepth = detectConfig.nSkipRate;
    if (!InitDisplay(AX_DISPDEV_TYPE::SECONDARY, dispVoConfig_1, nVoChn)) {
        return AX_FALSE;
    }

    /* verify */
    for (AX_U32 i = 0; i < m_currDeviceCount; ++i) {
        const auto& item = m_mapTask[i];
        if (item.task_id == "invalid" || item.task_status == 0) continue;

        /* VDEC has no scaler */
        const STREAMER_INFO_T &stream = m_mapStreamer[i]->GetStreamInfo();
        AX_U32 nMinW = std::max(detectConfig.nW, m_disp->GetVideoLayout()[0].u32Width);
        AX_U32 nMinH = std::max(detectConfig.nH, m_disp->GetVideoLayout()[0].u32Height);
        if (stream.nWidth < nMinW || stream.nHeight < nMinH) {
            LOG_M_E(TAG, "width %d x height %d of stream < %s > is not supported, please change video which at least > %d x %d",
                    stream.nWidth, stream.nHeight, stream.strPath.c_str(), nMinW, nMinH);
            return AX_FALSE;
        }
    }

    /* [7]: Init video Encoder and observer */
    streamConfig.nChnW[DISPVO_CHN] = m_disp->GetVideoLayout()[0].u32Width;
    streamConfig.nChnH[DISPVO_CHN] = m_disp->GetVideoLayout()[0].u32Height;
    streamConfig.nChnW[DETECT_CHN] = detectConfig.nW;
    streamConfig.nChnH[DETECT_CHN] = detectConfig.nH;
    if (!InitVenc(streamConfig)) {
        return AX_FALSE;
    }

    /*[8]: jenc initialize */
    if (!InitJenc(streamConfig)) {
        return AX_FALSE;
    }

    /* [9]: Init detector and observer */
    if (detectConfig.bEnable) {
        CDetectResult::GetInstance()->Clear();
        if (!InitDetector(detectConfig)) {
            return AX_FALSE;
        }
    }

    /* [10]: Init dispatchers */
    AX_U32 nDispType = 2;
    if (dispVoConfig_1.nDevId != -1) {
        nDispType = dispVoConfig_1.nDispType;
    }

    if (!streamConfig.nLinkMode) {
        if (!InitDispatcher(dispVoConfig.strBmpPath, nDispType)) {
            return AX_FALSE;
        }
    } else {
        m_mapDispatcher.clear();
        m_mapDispatchObserver.clear();
    }

    /* [11]: Initialize RTSP */
    if (!CAXRtspServer::GetInstance()->Init()) {
        return AX_FALSE;
    }

    /* [12]: Init video decoder */
    CDecodeTask::GetInstance()->Start();
    if (!InitDecoder(streamConfig)) {
        return AX_FALSE;
    }

    for (AX_U32 i = 0; i < m_currDeviceCount; ++i) {
        VDEC_ATTR_T tGrpAttr = m_mapVDecoder[i]->GetAttr();

        AX_U32 nFps = (AX_VDEC_DISPLAY_MODE_PREVIEW == tGrpAttr.enDecodeMode) ? 0 : tGrpAttr.nFps;

        if (m_dispSecondary) {
            if (1 /* DIFF */ == nDispType) {
                if ((i % 2) == 0) {
                    m_disp->SetChnFrameRate(m_disp->GetVideoChn(i / 2), nFps);
                } else {
                    m_dispSecondary->SetChnFrameRate(m_dispSecondary->GetVideoChn(i / 2), nFps);
                }
            } else {
                m_disp->SetChnFrameRate(m_disp->GetVideoChn(i), nFps);
                m_dispSecondary->SetChnFrameRate(m_dispSecondary->GetVideoChn(i), nFps);
            }
        } else {
            m_disp->SetChnFrameRate(m_disp->GetVideoChn(i), nFps);
        }
    }

    /* [13]: vo link vdec */
    if (streamConfig.nLinkMode) {
        if (dispVoConfig_1.nDevId != -1) {
            if (dispVoConfig_1.nDispType == 1) {
                AX_U32 nVoChn = m_currDeviceCount / 2;
                // primary
                for (AX_U32 i = 0; i < nVoChn; ++i) {
                    AX_S32 voGrp = (AX_S32)m_disp->GetVideoLayer();
                    AX_S32 voChn = (AX_S32)m_disp->GetVideoChn(i);
                    m_linker.Link({AX_ID_VDEC, (AX_S32)(i * 2), DISPVO_CHN}, {AX_ID_VO, voGrp, voChn});
                }
                // secondary
                for (AX_U32 i = 0; i < nVoChn; ++i) {
                    AX_S32 voGrp = (AX_S32)m_dispSecondary->GetVideoLayer();
                    AX_S32 voChn = (AX_S32)m_dispSecondary->GetVideoChn(i);
                    m_linker.Link({AX_ID_VDEC, (AX_S32)(i * 2 + 1), DISPVO_CHN}, {AX_ID_VO, voGrp, voChn});
                }
            } else if (dispVoConfig_1.nDispType == 0) {
                for (AX_U32 i = 0; i < m_currDeviceCount; ++i) {
                    // primary
                    {
                        AX_S32 voGrp = (AX_S32)m_disp->GetVideoLayer();
                        AX_S32 voChn = (AX_S32)m_disp->GetVideoChn(i);
                        LOG_C("link: vdec vdGrp %d vdChn %d ==> vo voGrp %d voChn %d", i, DISPVO_CHN, voGrp, voChn);
                        m_linker.Link({AX_ID_VDEC, (AX_S32)i, DISPVO_CHN}, {AX_ID_VO, voGrp, voChn});
                    }
                    // secondary
                    {
                        AX_S32 voGrp = (AX_S32)m_dispSecondary->GetVideoLayer();
                        AX_S32 voChn = (AX_S32)m_dispSecondary->GetVideoChn(i);
                        LOG_C("link: vdec vdGrp %d vdChn %d ==> vo voGrp %d voChn %d", i, DISPVO_CHN, voGrp, voChn);
                        m_linker.Link({AX_ID_VDEC, (AX_S32)i, DISPVO_CHN}, {AX_ID_VO, voGrp, voChn});
                    }
                }
            } else {
                LOG_M_E(TAG, "Invalid dual-screen display mode. mode=%d", __func__, dispVoConfig_1.nDispType);
                return AX_FALSE;
            }
        } else {
            for (AX_U32 i = 0; i < m_currDeviceCount; ++i) {
                AX_S32 voGrp = (AX_S32)m_disp->GetVideoLayer();
                AX_S32 voChn = (AX_S32)m_disp->GetVideoChn(i);
                LOG_C("link: vdec vdGrp %d vdChn %d ==> vo voGrp %d voChn %d", i, DISPVO_CHN, voGrp, voChn);
                m_linker.Link({AX_ID_VDEC, (AX_S32)i, DISPVO_CHN}, {AX_ID_VO, voGrp, voChn});
            }
        }
    }

#if defined(__RECORD_VB_TIMESTAMP__)
    AllocTimestampBufs();
#endif

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitWebrtc() {
    AX_CHAR szUID[32] = {0};
    if (!CSysUtils::GetUID(szUID, 32)) {
        return AX_FALSE;
    }
    std::string ax_uid(szUID);
    size_t pos = ax_uid.find(' ');
    if (pos != std::string::npos) {
        ax_uid = ax_uid.substr(pos + 3);
    }
    SdkConfig config;
    sprintf(config.uid, "%s", ax_uid.c_str());
    m_rtcCallback.OnMessage = [](const char* type, const uint8_t* data, const uint32_t size, void* pContext, bool online) {
        CBoxBuilder *builder = (CBoxBuilder*)pContext;
        if (builder) {
            builder->OnSignalMessage(type, reinterpret_cast<const char*>(data), size, pContext, online);
        }
    };
    if (!SdkInit(&config, &m_rtcCallback, this)) {
        LOG_M_E(TAG, "init webrtc failed.");
        return AX_FALSE;
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitDatabase() {
    Database *pDatabase = Database::GetInstance();
    if (pDatabase && !pDatabase->Init("./aibox.db")) {
        LOG_MM_E(TAG, "init database failed.");
        return AX_FALSE;
    }

    int32_t total = 0;
    auto devices = Database::GetInstance()->GetDeviceList(1, MAX_DECODE_STREAM_COUNT, -1, "", total);
    for (int32_t i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        if (i < total) {
            m_mapDevice.emplace(i, devices[i]);
        } else {
            DEVICE_ITEM_T item;
            item.device_id = "invalid";
            m_mapDevice.emplace(i, item);
        }
    }

    auto tasks = Database::GetInstance()->GetDeviceTaskList(1, MAX_DECODE_STREAM_COUNT, -1, "", total);
    for (int32_t i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        if (i < total) {
            m_mapTask.emplace(i, tasks[i]);
            CTaskManager::GetInstance()->MapChannelIDToTaskID(i, tasks[i].task_id);
        } else {
            DEVICE_TASK_ITEM_T item;
            item.task_id = "invalid";
            m_mapTask.emplace(i, item);
        }
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitStreamer(const STREAM_CONFIG_T &streamConfig) {
    for (size_t i = 0; i < m_currDeviceCount; ++i) {
        auto& item = m_mapTask[i];

        STREAMER_ATTR_T stAttr;
        stAttr.strPath = item.rtsp_url;
        stAttr.nMaxWidth = streamConfig.nMaxGrpW;
        stAttr.nMaxHeight = streamConfig.nMaxGrpH;
        stAttr.nCookie = (AX_S32)i;
        stAttr.bLoop = AX_TRUE;

        stAttr.nForceFps = streamConfig.nDefaultFps;
        stAttr.nMaxSendNaluIntervalMilliseconds = CBoxConfig::GetInstance()->GetUTConfig().nMaxSendNaluIntervalMilliseconds;

        auto streamHandler = CStreamerFactory::GetInstance()->CreateHandler(stAttr.strPath);
        if (!streamHandler) {
            return AX_FALSE;
        }

        if (!stAttr.strPath.empty() && item.task_status == 1) {
            if (!streamHandler->Init(stAttr)) {
                return AX_FALSE;
            }

            // add device to rtc
            SdkAddDevice(item.task_id.c_str());
        }

        m_mapStreamer.emplace(i, std::move(streamHandler));

        LOG_M_C(TAG, "stream %d: %s, %s", i, stAttr.strPath.c_str(), item.task_id.c_str());
    }

    if (!streamConfig.strSataPath.empty()) {
        for (AX_U32 i = 0; i < m_currDeviceCount; ++i) {
            STREAM_RECORD_ATTR_T stAttr = {i, streamConfig.nSataFileSize, streamConfig.nMaxSpaceSize, streamConfig.strSataPath};
            auto streamRecorder = make_unique<CStreamRecorder>();
            if (!streamRecorder) {
                return AX_FALSE;
            }

            if (!streamRecorder->Init(stAttr)) {
                return AX_FALSE;
            }

            m_mapStreamer[i]->RegObserver(streamRecorder.get());

            m_mapSataWritter.emplace(i, std::move(streamRecorder));
        }
    } else {
        m_mapSataWritter.clear();
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitDisplay(AX_DISPDEV_TYPE enDispDev, DISPVO_CONFIG_T &dispVoConfig, AX_U32 nChnCount) {
    if (dispVoConfig.nDevId == -1) {
        return AX_TRUE;
    }

    VO_LAYER fbLayer = INVALID_LAYER_ID;
    if (dispVoConfig.bShowFB) {
        if (AX_VO_OUTPUT_3840x2160_30 == dispVoConfig.nHDMI || AX_VO_OUTPUT_3840x2160_60 == dispVoConfig.nHDMI) {
            if (!InitFrameBuffer(3840, 2160, 0)) {
                return AX_FALSE;
            }

            fbLayer = 0;
        } else if (AX_VO_OUTPUT_1080P60 == dispVoConfig.nHDMI) {
            if (!InitFrameBuffer(1920, 1080, 0)) {
                return AX_FALSE;
            }

            fbLayer = 0;
        } else {
            LOG_MM_W(TAG, "unsupport fb configuration");
            dispVoConfig.bShowFB = AX_FALSE;
        }
    }

    if (AX_DISPDEV_TYPE::PRIMARY == enDispDev) {
        m_disp = make_unique<CVo>();
        if (!m_disp) {
            LOG_M_E(TAG, "%s: create display instance fail", __func__);
            return AX_FALSE;
        }
    } else if (AX_DISPDEV_TYPE::SECONDARY == enDispDev) {
        m_dispSecondary = make_unique<CVo>();
        if (!m_dispSecondary) {
            LOG_M_E(TAG, "%s: create secondary display instance fail", __func__);
            return AX_FALSE;
        }
    }

    VO_ATTR_T stAttr;
    stAttr.voDev = dispVoConfig.nDevId;
    stAttr.fbLayer = fbLayer;
    stAttr.enIntfType = AX_VO_INTF_HDMI;
    stAttr.enIntfSync = (AX_VO_INTF_SYNC_E)dispVoConfig.nHDMI;
    stAttr.nBgClr = 0x000000;
    if (AX_DISPDEV_TYPE::SECONDARY == enDispDev) {
        stAttr.nBgClr = 0x0000ff;
    }
    stAttr.nLayerDepth = dispVoConfig.nLayerDepth;
    stAttr.nTolerance = dispVoConfig.nTolerance;
    stAttr.strResDirPath = dispVoConfig.strResDirPath;
    stAttr.bShowLogo = dispVoConfig.bShowLogo;
    stAttr.bShowNoVideo = dispVoConfig.bShowNoVideo;
    stAttr.enMode = (dispVoConfig.bOnlineMode ? AX_VO_MODE_ONLINE : AX_VO_MODE_OFFLINE);
    stAttr.arrChns.resize(nChnCount);
    for (auto &&m : stAttr.arrChns) {
        m.nPriority = 0;
        m.nDepth = dispVoConfig.nChnDepth;
        if (m.nDepth < 2) {
            m.nDepth = 2;
        }
    }

    if (AX_DISPDEV_TYPE::PRIMARY == enDispDev) {
        if (!m_disp->Init(stAttr)) {
            return AX_FALSE;
        }
        m_dispObserver = CObserverMaker::CreateObserver<CVoObserver>(m_disp.get(), DISPVO_CHN);
        if (!m_dispObserver) {
            LOG_M_E(TAG, "%s: create display observer instance fail", __func__);
            return AX_FALSE;
        }
    } else if (AX_DISPDEV_TYPE::SECONDARY == enDispDev) {
        if (!m_dispSecondary->Init(stAttr)) {
            return AX_FALSE;
        }
        m_dispObserverSecondary = CObserverMaker::CreateObserver<CVoObserver>(m_dispSecondary.get(), DISPVO_CHN);
        if (!m_dispObserverSecondary) {
            LOG_M_E(TAG, "%s: create display observer instance fail", __func__);
            return AX_FALSE;
        }
    }
    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitVenc(const STREAM_CONFIG_T& streamConfig) {
    for (AX_U8 i = 0; i < m_currDeviceCount; i++) {
        VIDEO_CONFIG_T tConfig;
        do {
            const STREAMER_INFO_T &stInfo = m_mapStreamer[i]->GetStreamInfo();
            tConfig.nChannel = i;
            tConfig.ePayloadType = PT_H264;
            tConfig.nGOP = stInfo.nFps==0 ? 30 : stInfo.nFps;
            tConfig.fFramerate = stInfo.nFps==0 ? 30 : stInfo.nFps;
            tConfig.nWidth = m_disp->GetVideoLayout()[0].u32Width;
            tConfig.nHeight = m_disp->GetVideoLayout()[0].u32Height;
            tConfig.nBufSize = 3840 * 2160 * 3 / 2;
            tConfig.nBitrate =  8192;
            tConfig.bFBC = AX_FALSE;
            tConfig.nInFifoDepth = 1;
            tConfig.nOutFifoDepth = 1;
            tConfig.bLink = AX_FALSE;
            tConfig.eRcType = AX_VENC_RC_MODE_H264VBR;
            tConfig.eMemSource = AX_MEMORY_SOURCE_CMM;
            tConfig.stEncodeCfg[0].ePayloadType = tConfig.ePayloadType;
            tConfig.stEncodeCfg[0].stRCInfo[0].eRcType = AX_VENC_RC_MODE_H264VBR;
            tConfig.stEncodeCfg[0].stRCInfo[0].nMinQp = 0;
            tConfig.stEncodeCfg[0].stRCInfo[0].nMaxQp = 51;
            tConfig.stEncodeCfg[0].stRCInfo[0].nMinIQp = 0;
            tConfig.stEncodeCfg[0].stRCInfo[0].nMaxIQp = 51;
            tConfig.stEncodeCfg[0].stRCInfo[0].nMinIProp = 10;
            tConfig.stEncodeCfg[0].stRCInfo[0].nMaxIProp = 40;
            tConfig.stEncodeCfg[0].stRCInfo[0].nIntraQpDelta = -2;
            auto pEncoder = make_unique<CVideoEncoder>(tConfig);

            if (!pEncoder->Init()) {
                LOG_MM_E(TAG, "Init video Encoder fail!!!!");
                break;
            }

            if (!pEncoder->InitParams()) {
                LOG_MM_E(TAG, "Init venc params %d failed.", tConfig.nChannel);
                return AX_FALSE;
            }


            m_mapVencObserver[i] = CObserverMaker::CreateObserver<CVencObserver>(pEncoder.get());

            /* register rtsp  */
            m_mapRtspObserver[i] = CObserverMaker::CreateObserver<CAXRtspObserver>(CAXRtspServer::GetInstance());
            pEncoder->RegObserver(m_mapRtspObserver[i].get()); // register each rtsp observer to each encoder instance 

            m_mapVEncoder.emplace(i, std::move(pEncoder));
        } while (0);
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitJenc(const STREAM_CONFIG_T& streamConfig) {
    JPEG_CONFIG_T tJencCfg;

    do {
        tJencCfg.nSrcFrameRate = 0;
        tJencCfg.nWidth = streamConfig.nChnW[DISPVO_CHN];
        tJencCfg.nHeight = streamConfig.nChnH[DISPVO_CHN];
        tJencCfg.bLink = AX_FALSE;
        tJencCfg.nChannel = 33;
        tJencCfg.nPipeSrc = 0;
        tJencCfg.nJpegType = 5;
        tJencCfg.nInFifoDepth = 1;
        tJencCfg.nOutFifoDepth = 1;
        tJencCfg.eMemSource = (AX_MEMORY_SOURCE_E)1;
        tJencCfg.nQpLevel = 70;
        tJencCfg.nDstFrameRate = 1;
        tJencCfg.nBufSize = tJencCfg.nWidth * tJencCfg.nHeight * 3 / 2;

        m_jpegEncoder = std::make_unique<CJpegEncoder>(tJencCfg);
        if (!m_jpegEncoder) {
            LOG_MM_E(TAG, "Create jpeg encoder instance failed.");
            return AX_FALSE;
        }

        if (!m_jpegEncoder->Init()) {
            break;
        }

        if (!m_jpegEncoder->InitParams()) {
            return AX_FALSE;
        }

        // m_mapJEncoder[i]->RegObserver(mqtt_client.get());
    } while (0);

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitDispRecorder(const string &strRecordPath, AX_S32 nMaxRecordSize, AX_BOOL bMP4) {
    m_dispRecorder = make_unique<CBoxRecorder>();
    if (!m_dispRecorder) {
        LOG_M_E(TAG, "%s: create record instance fail", __func__);
        return AX_FALSE;
    }

    VENC_CONFIG_T vencConfig = CBoxConfig::GetInstance()->GetVencConfig();
    const VO_ATTR_T &tVoAttr = m_disp->GetAttr();
    BOX_RECORDER_ATTR_T conf;
    conf.veChn = 0;
    conf.nFifoDepth[0] = vencConfig.nFifoDepth[0];
    conf.nFifoDepth[1] = vencConfig.nFifoDepth[1];
    conf.nW = tVoAttr.nW;
    conf.nH = tVoAttr.nH;
    conf.nFps = tVoAttr.nHz;
    conf.ePayloadType = (AX_PAYLOAD_TYPE_E)(vencConfig.nPayloadType);
    conf.stRC.eRcType = (AX_VENC_RC_MODE_E)(vencConfig.nRCType);
    conf.stRC.nMinQp = vencConfig.nMinQp;
    conf.stRC.nMaxQp = vencConfig.nMaxQp;
    conf.stRC.nMinIQp = vencConfig.nMinIQp;
    conf.stRC.nMaxIQp = vencConfig.nMaxIQp;
    conf.stRC.nMaxIProp = vencConfig.nMaxIProp;
    conf.stRC.nMinIProp = vencConfig.nMinIProp;
    conf.stRC.nIntraQpDelta = vencConfig.nIntraQpDelta;
    conf.nGop = vencConfig.nGop;
    conf.nBitRate = vencConfig.nBitRate;
    conf.strRecordPath = strRecordPath;
    conf.nMaxRecordSize = ((nMaxRecordSize <= 0) ? 0 : nMaxRecordSize);
    conf.bMuxer = bMP4;
    conf.bLinkMode = AX_TRUE;
    if (!m_dispRecorder->Init(conf)) {
        return AX_FALSE;
    }

    /* link from vo draw layer to venc */
    m_linker.Link({AX_ID_VO, (AX_S32)m_disp->GetVideoLayer(), 0}, {AX_ID_VENC, (AX_S32)conf.veChn, 0});
    LOG_M_N(TAG, "enable recording, save path %s", strRecordPath.c_str());

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitDispatcher(const string &strFontPath, AX_U32 nDispType) {
    for (AX_U32 i = 0; i < m_currDeviceCount; ++i) {
        auto dispatcher = make_unique<CDispatcher>();
        if (!dispatcher) {
            LOG_M_E(TAG, "%s: create dispatcher %d instance fail", __func__, i);
            return AX_FALSE;
        } else {
            if (m_dispObserverSecondary) {
                dispatcher->RegObserver(m_dispObserverSecondary.get());
            }
            if (m_dispObserver) {
                dispatcher->RegObserver(m_dispObserver.get());
            }

            if (m_mapVencObserver[i]) {
                dispatcher->RegObserver(m_mapVencObserver[i].get());
            }

            if (m_jpegEncoder) {
                dispatcher->RegJpegStage(m_jpegEncoder.get());
            }
        }

        DISPATCH_ATTR_T stAttr;
        stAttr.vdGrp = i;
        stAttr.strBmpFontPath = strFontPath;
        stAttr.nDepth = -1;
        stAttr.enDispType = AX_DISP_TYPE(nDispType);
        if (!dispatcher->Init(stAttr)) {
            return AX_FALSE;
        }

        m_mapDispatchObserver[i] = CObserverMaker::CreateObserver<CDispatchObserver>(dispatcher.get(), DISPVO_CHN);
        if (!m_mapDispatchObserver[i]) {
            LOG_M_E(TAG, "%s: create dispatch %d observer instance fail", __func__, i);
            return AX_FALSE;
        }

        m_mapDispatcher.emplace(i, std::move(dispatcher));
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitDetector(const DETECT_CONFIG_T &detectConfig) {
    for (size_t i = 0; i < m_currDeviceCount; ++i) {
        DETECTOR_ATTR_T tDetectAttr;
        tDetectAttr.nSkipRate = detectConfig.nSkipRate;
        tDetectAttr.nW = detectConfig.nW;
        tDetectAttr.nH = detectConfig.nH;
        tDetectAttr.nDepth = detectConfig.nDepth;
        tDetectAttr.strModelPath = detectConfig.strModelPath;
        tDetectAttr.nChannelNum = AX_MIN(detectConfig.nChannelNum, DETECTOR_MAX_CHN_NUM);
        for (AX_U32 i = 0; i < tDetectAttr.nChannelNum; ++i) {
            tDetectAttr.tChnAttr[i].nPPL = detectConfig.tChnParam[i].nPPL;
            tDetectAttr.tChnAttr[i].nVNPU = detectConfig.tChnParam[i].nVNPU;
            tDetectAttr.tChnAttr[i].bTrackEnable = detectConfig.tChnParam[i].bTrackEnable;
        }

        auto detect = make_unique<CDetector>();
        if (!detect->Init(tDetectAttr)) {
            return AX_FALSE;
        }

        m_mapDetectObserver[i] = CObserverMaker::CreateObserver<CDetectObserver>(detect.get(), DETECT_CHN);
        if (!m_mapDetectObserver[i]) {
            LOG_M_E(TAG, "%s: create detect observer fail", __func__);
            return AX_FALSE;
        }

        m_mapDetect.emplace(i, std::move(detect));
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitDecoder(const STREAM_CONFIG_T &streamConfig) {
    const COMPRESS_CONFIG_T fbc = CBoxConfig::GetInstance()->GetCompressConfig();
    const DETECT_CONFIG_T &detCfg = CBoxConfig::GetInstance()->GetDetectConfig();

    for (size_t i = 0; i < m_currDeviceCount; ++i) {
        const STREAMER_INFO_T &stInfo = m_mapStreamer[i]->GetStreamInfo();

        VDEC_ATTR_T tGrpAttr;
        tGrpAttr.enCodecType = stInfo.eVideoType;
        tGrpAttr.nWidth = ALIGN_UP(streamConfig.nMaxGrpW, 16);  /* H264 MB 16x16 */
        tGrpAttr.nHeight = ALIGN_UP(streamConfig.nMaxGrpH, 16); /* H264 MB 16x16 */

        if (0 == streamConfig.nDefaultFps || STREAM_TYPE_E::RTSP == stInfo.eStreamType) {
            /* if default fps is 0 or RTSP, fps is parsed by streamer */
            tGrpAttr.nFps = stInfo.nFps;
        } else {
            /* use configured fps for file streamer */
            tGrpAttr.nFps = streamConfig.nDefaultFps;
        }

        if (STREAM_TYPE_E::FILE == stInfo.eStreamType) {
            /* TODO: debug specified fps for VO module */
            char name[32];
            sprintf(name, "VDEC_GRP%ld_DECODED_FPS", i);
            const char *env = getenv(name);
            if (env) {
                tGrpAttr.nFps = atoi(env);
            }
        }

        tGrpAttr.bPrivatePool = (2 == streamConfig.nUserPool) ? AX_TRUE : AX_FALSE;

        if (STREAM_TYPE_E::RTSP == stInfo.eStreamType) {
            /* RTSP: always preview + frame mode */
            tGrpAttr.enDecodeMode = AX_VDEC_DISPLAY_MODE_PREVIEW;
            tGrpAttr.enInputMode = AX_VDEC_INPUT_MODE_FRAME;
            tGrpAttr.nMaxStreamBufSize = tGrpAttr.nWidth * tGrpAttr.nHeight * 3 / 2;
        } else {
            /* FILE: playback + frame or stream mode according configuration */
            tGrpAttr.enDecodeMode = AX_VDEC_DISPLAY_MODE_PLAYBACK;
            if (0 == streamConfig.nInputMode) {
                tGrpAttr.enInputMode = AX_VDEC_INPUT_MODE_FRAME;
                tGrpAttr.nMaxStreamBufSize = tGrpAttr.nWidth * tGrpAttr.nHeight * 3 / 2;
            } else {
                tGrpAttr.enInputMode = AX_VDEC_INPUT_MODE_STREAM;
                tGrpAttr.nMaxStreamBufSize = streamConfig.nMaxStreamBufSize;
            }
        }

        for (AX_U32 j = 0; j < MAX_VDEC_CHN_NUM; ++j) {
            VDEC_CHN_ATTR_T &tChnAttr = tGrpAttr.stChnAttr[j];
            switch (j) {
                case VDEC_CHN0:
                    /* pp0 disable, because scaler is not support */
                    tChnAttr.bEnable = AX_FALSE;
                    break;
                case DISPVO_CHN:
                    /* pp1 scaler max. 4096x2160 */
                    tChnAttr.bEnable = AX_TRUE;
                    tChnAttr.bLinked = AX_TRUE;
                    tChnAttr.stAttr.u32PicWidth = streamConfig.nChnW[j];
                    tChnAttr.stAttr.u32PicHeight = streamConfig.nChnH[j];
                    tChnAttr.stAttr.u32FrameStride = ALIGN_UP(tChnAttr.stAttr.u32PicWidth, VDEC_STRIDE_ALIGN);
                    if (0 == streamConfig.nLinkMode) {
                        tChnAttr.stAttr.u32OutputFifoDepth = streamConfig.nChnDepth[j];
                    } else {
                        tChnAttr.stAttr.u32OutputFifoDepth = 0;
                    }
                    tChnAttr.stAttr.enOutputMode = AX_VDEC_OUTPUT_SCALE;
                    tChnAttr.stAttr.enImgFormat = AX_FORMAT_YUV420_SEMIPLANAR;
                    tChnAttr.stAttr.stCompressInfo.enCompressMode = (AX_COMPRESS_MODE_E)(fbc.nMode);
                    if (AX_COMPRESS_MODE_LOSSY == fbc.nMode) {
                        tChnAttr.stAttr.stCompressInfo.u32CompressLevel = fbc.nLv;
                    }
                    break;
                case DETECT_CHN:
                    /* pp2 scaler max. 1920x1080 */
                    tChnAttr.bEnable = (detCfg.bEnable ? AX_TRUE : AX_FALSE);
                    if (tChnAttr.bEnable) {
                        tChnAttr.bLinked = AX_FALSE; /* detect chn is not linked to vo */
                        tChnAttr.stAttr.u32PicWidth = streamConfig.nChnW[j];
                        tChnAttr.stAttr.u32PicHeight = streamConfig.nChnH[j];
                        tChnAttr.stAttr.u32FrameStride = ALIGN_UP(tChnAttr.stAttr.u32PicWidth, VDEC_STRIDE_ALIGN);
                        tChnAttr.stAttr.u32OutputFifoDepth = streamConfig.nChnDepth[j];
                        tChnAttr.stAttr.enOutputMode = AX_VDEC_OUTPUT_SCALE;
                        tChnAttr.stAttr.enImgFormat = AX_FORMAT_YUV420_SEMIPLANAR;
                        tChnAttr.stAttr.stCompressInfo.enCompressMode = AX_COMPRESS_MODE_NONE;
#ifdef __VDEC_PP_FRAME_CTRL__
                        if (detCfg.nSkipRate > 1) {
                            tChnAttr.stAttr.stOutputFrmRate.bFrmRateCtrl = AX_TRUE;
                            tChnAttr.stAttr.stOutputFrmRate.f32DstFrmRate = stInfo.nFps * 1.0 / detCfg.nSkipRate;
                        }
#endif
                    }
                    break;
                default:
                    break;
            }
        }

        m_mapVDecoder[i] = make_unique<CVideoDecoder>();
        if (!m_mapVDecoder[i]) {
            LOG_M_E(TAG, "%s: create video decoder %d instance fail", __func__, i);
            return AX_FALSE;
        }

        if (!m_mapVDecoder[i]->Init(tGrpAttr)) {
            return AX_FALSE;
        }
    }

    for (size_t i = 0; i < m_currDeviceCount; ++i) {
        /* register vdec to streamer */
        m_mapStreamer[i]->RegObserver(m_mapVDecoder[i].get());

        AX_VDEC_GRP vdGrp = (AX_VDEC_GRP)i;

        if (!streamConfig.nLinkMode) {
            m_mapVDecoder[i]->RegisterObserver(DISPVO_CHN, m_mapDispatchObserver[i].get());
        }

        if (m_mapDetectObserver[i]) {
            m_mapVDecoder[i]->RegisterObserver(DETECT_CHN, m_mapDetectObserver[i].get());
        }

        VDEC_ATTR_T tGrpAttr = m_mapVDecoder[i]->GetAttr();
        for (AX_U32 j = 0; j < MAX_VDEC_CHN_NUM; ++j) {
            if (!tGrpAttr.stChnAttr[j].bEnable) {
                continue;
            }

            VDEC_CHN_ATTR_T &stChn = tGrpAttr.stChnAttr[j];
            AX_U32 nBlkSize = CVideoDecoder::GetBlkSize(stChn.stAttr.u32PicWidth, stChn.stAttr.u32PicHeight, tGrpAttr.enCodecType,
                                                        &stChn.stAttr.stCompressInfo, stChn.stAttr.enImgFormat);

            if (tGrpAttr.bPrivatePool) {
                /* fixme: we should calculate blksize by SPS such as sps.frame_cropping_flags */
                stChn.stAttr.u32FrameBufSize = nBlkSize;
                stChn.stAttr.u32FrameBufCnt = streamConfig.nChnDepth[j];
                m_mapVDecoder[i]->SetChnAttr(j, stChn.stAttr);
                continue;
            }

            if (0 == streamConfig.nUserPool) {
                CAXPoolManager::GetInstance()->AddBlockToFloorPlan(nBlkSize, streamConfig.nChnDepth[j]);
                LOG_M_C(TAG, "VDEC vdGrp %d vdChn %d blkSize %d blkCount %d", vdGrp, j, nBlkSize, streamConfig.nChnDepth[j]);
            } else {
                AX_POOL_CONFIG_T stPoolConfig;
                memset(&stPoolConfig, 0, sizeof(stPoolConfig));
                stPoolConfig.MetaSize = 4096;
                stPoolConfig.BlkSize = nBlkSize;
                stPoolConfig.BlkCnt = streamConfig.nChnDepth[j];
                stPoolConfig.IsMergeMode = AX_FALSE;
                stPoolConfig.CacheMode = POOL_CACHE_MODE_NONCACHE;
                sprintf((AX_CHAR *)stPoolConfig.PoolName, "vdec_%ld_pp%d_pool", i, j);
                AX_POOL pool = CAXPoolManager::GetInstance()->CreatePool(stPoolConfig);
                if (AX_INVALID_POOLID == pool) {
                    return AX_FALSE;
                }

                if (!m_mapVDecoder[i]->AttachPool((AX_VDEC_CHN)j, pool)) {
                    return AX_FALSE;
                }

                m_pool[i] = pool;

                LOG_M_C(TAG, "pool %2d (blkSize %d blkCount %d) is attached to VDEC vdGrp %d vdChn %d", pool, stPoolConfig.BlkSize,
                        stPoolConfig.BlkCnt, vdGrp, j);
            }
        }
    }

    if (0 == streamConfig.nUserPool) {
        if (!CAXPoolManager::GetInstance()->CreateFloorPlan(512)) {
            return AX_FALSE;
        }
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::DeInit(AX_VOID) {
    CDecodeTask::GetInstance()->Stop();

    /* destory instances */
#define DESTORY_INSTANCE(p) \
    do {                    \
        if (p) {            \
            p->DeInit();    \
            p = nullptr;    \
        }                   \
    } while (0)

    for (auto &m : m_mapStreamer) {
        DESTORY_INSTANCE(m.second);
    }

    for (auto &&m : m_mapSataWritter) {
        DESTORY_INSTANCE(m.second);
    }

    for (auto &&m : m_mapDispatcher) {
        DESTORY_INSTANCE(m.second);
    }
    m_mapDispatcher.clear();

    /* If private pool, destory consumer before producer */
    DESTORY_INSTANCE(m_disp);
    DESTORY_INSTANCE(m_dispSecondary);
    CAXRtspServer::GetInstance()->DeInit();

    for (auto &&m : m_mapDetect) {
        DESTORY_INSTANCE(m.second);
    }

    for (auto &&m : m_mapVDecoder) {
        DESTORY_INSTANCE(m.second);
    }

#undef DESTORY_INSTANCE

#if defined(__RECORD_VB_TIMESTAMP__)
    FreeTimestampBufs();
#endif

    m_sys.DeInit();
    m_sys.DeInitAppLog();

    SdkDispose();

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::Start(AX_VOID) {
    if (!Init()) {
        DeInit();
        return AX_FALSE;
    }

    do {
        if (m_dispRecorder) {
            if (!m_dispRecorder->Start()) {
                return AX_FALSE;
            }
        }

        if (m_disp) {
            if (!m_disp->Start()) {
                return AX_FALSE;
            }
        }

        if (m_dispSecondary) {
            if (!m_dispSecondary->Start()) {
                return AX_FALSE;
            }
        }

        for (auto &m : m_mapDetect) {
            if (m.second) {
                if (!m.second->Start()) {
                    return AX_FALSE;
                }
            }
        }

        for (auto &m : m_mapVEncoder) {
            if (m.second) {
                STAGE_START_PARAM_T tStartParam;
                tStartParam.bStartProcessingThread = AX_TRUE;
                m.second->Start(&tStartParam);
            }
        }

        if (m_jpegEncoder) {
            STAGE_START_PARAM_T tStartParam;
            tStartParam.bStartProcessingThread = AX_FALSE;
            m_jpegEncoder->Start(&tStartParam);
        }

        if (!CAXRtspServer::GetInstance()->Start()) {
            LOG_MM_E(TAG, "Start rtsp server failed.");
            return AX_FALSE;
        }

        for (auto &m : m_mapDispatcher) {
            if (m.second) {
                if (!m.second->Start()) {
                    return AX_FALSE;
                }
            }
        }

        for (auto &m : m_mapVDecoder) {
            auto &item = m_mapTask[m.first];
            if (item.task_id == "invalid" || item.task_status == 0) continue;
            if (m.second) {
                if (!m.second->Start()) {
                    return AX_FALSE;
                }
            }
        }

        for (auto &m : m_mapSataWritter) {
            // auto &item = m_mapTask[m.first];
            // if (item.task_id == "invalid" || item.task_status == 0) continue;
            if (m.second) {
                if (!m.second->Start()) {
                    return AX_FALSE;
                }
            }
        }

        for (auto &m : m_mapStreamer) {
            auto &item = m_mapTask[m.first];
            if (item.task_id == "invalid" || item.task_status == 0) continue;
            if (m.second) {
                thread t([](IStreamHandler *p) { p->Start(); }, m.second.get());
                t.detach();
            }
        }

        return AX_TRUE;

    } while (0);

    StopAllStreams();
    WaitDone();
    return AX_FALSE;
}

AX_BOOL CBoxBuilder::WaitDone(AX_VOID) {
    STREAM_CONFIG_T streamConfig = CBoxConfig::GetInstance()->GetStreamConfig();
    m_linker.UnlinkAll();

    for (auto &m : m_mapSataWritter) {
        if (m.second) {
            m.second->Stop();
        }
    }

    for (auto &m : m_mapDetect) {
        if (m.second) {
            m.second->Stop();
        }
    }

    for (auto &m : m_mapVEncoder) {
        if (m.second) {
            m.second->Stop();
        }
    }

    if (m_jpegEncoder) {
        m_jpegEncoder->Stop();
    }

    if (m_dispRecorder) {
        m_dispRecorder->Stop();
    }

    if (m_disp) {
        m_disp->Stop();
    }

    if (m_dispSecondary) {
        m_dispSecondary->Stop();
    }

    for (auto &m : m_mapDispatcher) {
        if (m.second) {
            m.second->Stop();
        }
    }

    for (auto &m : m_mapVDecoder) {
        if (m.second) {
            m.second->Stop();
        }
    }

    CAXRtspServer::GetInstance()->Stop();

    DeInit();
    return AX_TRUE;
}

AX_BOOL CBoxBuilder::QueryStreamsAllEof(AX_VOID) {
    AX_U32 nEofCnt = 0;

    STREAMER_STAT_T stStat;
    for (auto &m : m_mapStreamer) {
        if (m.second) {
            m.second->QueryStatus(stStat);
            if (!stStat.bStarted) {
                ++nEofCnt;
            }
        } else {
            ++nEofCnt;
        }
    }

    return (nEofCnt >= m_mapStreamer.size()) ? AX_TRUE : AX_FALSE;
}

AX_BOOL CBoxBuilder::StopAllStreams(AX_VOID) {
    AX_U32 nCount = m_mapStreamer.size();

    vector<thread> v;
    v.reserve(nCount);
    for (auto &m : m_mapStreamer) {
        if (m.second) {
            STREAMER_STAT_T stStat;
            if (m.second->QueryStatus(stStat) && stStat.bStarted) {
                v.emplace_back([](IStreamHandler *p) { p->Stop(); }, m.second.get());
            }
        }
    }

    for (auto &&m : v) {
        if (m.joinable()) {
            m.join();
        }
    }

    for (AX_U32 i = 0; i < nCount; ++i) {
        if (m_mapSataWritter.size() > i && m_mapSataWritter[i]) {
            m_mapStreamer[i]->UnRegObserver(m_mapSataWritter[i].get());
        }

        if (!m_mapStreamer[i]->UnRegObserver(m_mapVDecoder[i].get())) {
            LOG_M_E(TAG, "UnRegObserver video decoder failed.");
        }
    }

    for (AX_U32 i = 0; i < nCount; ++i) {
        m_mapVDecoder[i]->UnRegisterObserver(DISPVO_CHN, m_mapDispatchObserver[i].get());

        if (m_mapDetectObserver[i]) {
            m_mapVDecoder[i]->UnRegisterObserver(DETECT_CHN, m_mapDetectObserver[i].get());
        }
    }

    for (auto &m : m_mapDispatcher) {
        if (m_dispObserver) {
            m.second->UnRegObserver(m_dispObserver.get());
        }

        if (m_dispObserverSecondary) {
            m.second->UnRegObserver(m_dispObserverSecondary.get());
        }

        m.second->Clear();
    }

    for (auto &m : m_mapDetect) {
        m.second->Clear();
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::CheckDiskSpace(const STREAM_CONFIG_T &streamConfig) {
    const AX_U32 TOTAL_STREAM_COUNT = streamConfig.v.size();

    AX_U64 nUsedSpace = {0};
    for (AX_U32 i = 0; i < TOTAL_STREAM_COUNT; ++i) {
        std::string dirPath = GET_SAVE_DIR(streamConfig.strSataPath, i);
        CDiskHelper::CreateDir(dirPath.c_str(), AX_FALSE);
        nUsedSpace += CDiskHelper::GetDirSize(dirPath.c_str());
    }

    AX_U64 nNeedSpace = streamConfig.nMaxSpaceSize * TOTAL_STREAM_COUNT;
    AX_U64 nFreeSpace = CDiskHelper::GetFreeSpaceSize(streamConfig.strSataPath.c_str());

    LOG_M_C(TAG, "free space %lld(%lld MB), used space %lld(%lld MB), need space %lld(%lld MB)", nFreeSpace, nFreeSpace >> 20, nUsedSpace,
            nUsedSpace >> 20, nNeedSpace, nNeedSpace >> 20);

    if ((nFreeSpace + nUsedSpace) < nNeedSpace) {
        LOG_M_E(TAG, "no enough space to save, free %lld(%lld MB) + used space %lld(%lld MB), < %lld(%lld MB)", nFreeSpace,
                nFreeSpace >> 20, nUsedSpace, nUsedSpace >> 20, nNeedSpace, nNeedSpace >> 20);
        return AX_FALSE;
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitFrameBuffer(AX_U32 width, AX_U32 height, AX_U8 fb) {
    AX_CHAR name[32] = {0};
    sprintf(name, "/dev/fb%d", fb);
    AX_S32 fd = open(name, O_RDWR);
    if (fd < 0) {
        LOG_MM_E(TAG, "open %s fail, %s", name, strerror(errno));
        return AX_FALSE;
    }

    AX_S32 ret;

    do {
        struct fb_var_screeninfo vsc = {0};
        struct fb_fix_screeninfo fsc = {0};
        ret = ioctl(fd, FBIOGET_VSCREENINFO, &vsc);
        if (ret < 0) {
            LOG_MM_E(TAG, "get VSCREENINFO fail, %s", strerror(errno));
            break;
        }

        vsc.xres = width;
        vsc.xres_virtual = width;
        vsc.yres = height;
        vsc.yres_virtual = height;
        vsc.transp = {0, 8, 0};
        vsc.red = {24, 8, 0};
        vsc.green = {16, 8, 0};
        vsc.blue = {8, 8, 0};
        vsc.bits_per_pixel = 32; /* ARGB888 */
        ret = ioctl(fd, FBIOPUT_VSCREENINFO, &vsc);
        if (ret < 0) {
            LOG_MM_E(TAG, "put VSCREENINFO fail, %s", strerror(errno));
            break;
        }

        ret = ioctl(fd, FBIOGET_FSCREENINFO, &fsc);
        if (AX_SUCCESS != ret) {
            LOG_MM_E(TAG, "get FSCREENINFO, %s", strerror(errno));
            break;
        }

        size_t sz = vsc.xres * vsc.yres * vsc.bits_per_pixel / 8;
        AX_U8 *buf = (AX_U8 *)mmap(0, sz, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (!buf) {
            LOG_MM_E(TAG, "mmap %d fail, %s", sz, strerror(errno));
            break;
        } else {
            memset(buf, 0, sz);
        }

        AX_S32 bytesPerPixel = vsc.bits_per_pixel / 8;

        constexpr AX_U32 x = 0;
        constexpr AX_U32 y = 0;
        AX_U32 pos = x * bytesPerPixel + y * fsc.line_length;

        for (AX_U32 i = 0; i < width; ++i) {
            for (AX_U32 j = 0; j < height; ++j) {
                buf[pos + i * bytesPerPixel + j * fsc.line_length] = 64;      /* A */
                buf[pos + i * bytesPerPixel + j * fsc.line_length + 1] = 128; /* B */
                buf[pos + i * bytesPerPixel + j * fsc.line_length + 2] = 255; /* G */
                buf[pos + i * bytesPerPixel + j * fsc.line_length + 3] = 128; /* R */
            }
        }

        ret = munmap(buf, sz);
        if (AX_SUCCESS != ret) {
            LOG_MM_E(TAG, "munmap %p, %s", buf, strerror(errno));
            break;
        }

        close(fd);
        return AX_TRUE;

    } while (0);

    close(fd);
    return AX_FALSE;
}

AX_VOID CBoxBuilder::OnSignalMessage(const char* type, const char* msg, const uint32_t size, void* context, bool online/* = false*/) {
    std::string message;
	if (msg == nullptr || size == 0) {
		message = "{}";
	} else {
		message = std::string(msg, size);
	}
    LOG_M_C(TAG, "Received signal message type: %s, msg: %s, online: %s", type, message.c_str(), (online ? "true" : "false"));

    Json::Value root;
    Json::Reader reader;

    try {
		reader.parse(message, root);
        if (!root.isObject()) {
            throw std::runtime_error("JSON root is not an object");
        }
	} catch (const std::exception& ex) {
		SdkSendMessage(type, "invalid json string.", 400, "{}", online);
		return;
	}

    std::string msg_type(type);
    if (msg_type == "LOGIN") {
        std::string account = root.get("account", "").asString();
        std::string password = root.get("password", "").asString();
        if (account.empty() || password.empty()) {
            SdkSendMessage(type, "account or password is empty.", 400, "{}", online);
            return;
        }

        onLogin(msg_type, account, password);
        return;
    } else if (msg_type == "LOGOUT") {
        onLogout(msg_type);
        return;
    }

    if (!m_isLogin) {
        SdkSendMessage(type, "please login first", 10001, "{}", online);
        return;
    }

    if (msg_type == "POST_PASSWORD") {
        std::string account = root.get("account", "").asString();
        std::string old_password = root.get("oldPassword", "").asString();
        std::string new_password = root.get("newPassword", "").asString();
        if (account.empty() || old_password.empty() || new_password.empty()) {
            SdkSendMessage(type, "account or password is empty.", 400, "{}", online);
            return;
        }

        onModifyPassword(msg_type, account, old_password, new_password);
    } else if (msg_type == "GET_DEVICES_INFO") {
        onBoxGetStatus(msg_type);
    } else if (msg_type == "GET_DEVICE_VERSION") {
        onBoxGetVersion(msg_type);
    } else if (msg_type == "APP_INSTALL") {
        std::string file_name = root.get("filename", "").asString();
        std::string file_path = "./uploads/" + file_name;

        // check if the file exists
        if (file_name.empty() || access(file_path.c_str(), F_OK) != 0) {
            SdkSendMessage(msg_type.c_str(), "file not found.", 404, "{}", online);
            return;
        }
        onBoxAppInstall(msg_type, file_path);
    } else if (msg_type == "FIRMWARE_INSTALL") {
        std::string file_name = root.get("filename", "").asString();
        std::string file_path = "./uploads/" + file_name;

        // check if the file exists
        if (file_name.empty() || access(file_path.c_str(), F_OK) != 0) {
            SdkSendMessage(type, "file not found.", 404, "{}", online);
            return;
        }
        onBoxFirmwareInstall(msg_type, file_path);
    } else if (msg_type == "RESTART_APP_SERVICE") {
        onBoxRestartService(msg_type);
    } else if (msg_type == "SET_DEVICE_REBOOT") {
        onBoxReboot(msg_type);
    } else if (msg_type == "SYNC_SYSTEM_TIME") {
        int32_t year = root.get("year", 2025).asInt();
        int32_t month = root.get("month", 7).asInt();
        int32_t day = root.get("day", 15).asInt();
        int32_t hour = root.get("hour", 17).asInt();
        int32_t minute = root.get("minute", 15).asInt();
        int32_t second = root.get("second", 20).asInt();
        onBoxSyncSystemTime(msg_type, year, month, day, hour, minute, second);
    } else if (msg_type == "GET_DEVICES_LIST") { // 获取通道列表
        int32_t page = root.get("page", 1).asInt();
        int32_t size = root.get("size", 10).asInt();
        int32_t status = root.get("status", -1).asInt();
        std::string name = root.get("name", "").asString();
        onDeviceGetList(msg_type, page, size, status, name);
    } else if (msg_type == "DEVICE_ADD") { // 添加通道
        std::string name = root.get("name", "").asString();
        std::string describe = root.get("describe", "").asString();
        std::string url = root.get("url", "").asString();
        onDeviceAdd(msg_type, name, describe, url);
    } else if (msg_type == "DEVICE_UPDATE") { // 更新通道
        std::string id = root.get("id", "").asString();
        std::string name = root.get("name", "").asString();
        std::string describe = root.get("describe", "").asString();
        std::string rtsp_url = root.get("url", "").asString();
        onDeviceUpdate(msg_type, id, name, describe, rtsp_url);
    } else if (msg_type == "DEVICE_REMOVE") { // 删除通道
        std::string id = root.get("id", "").asString();
        onDeviceRemove(msg_type, id);
    } else if (msg_type == "GET_DEVICES_TASK_LIST") { // 获取任务列表
        int32_t page = root.get("page", 1).asInt();
        int32_t size = root.get("size", 10).asInt();
        int32_t status = root.get("status", -1).asInt();
        std::string name = root.get("name", "").asString();
        onDeviceTaskGetList(msg_type, page, size, status, name);
    } else if (msg_type == "GET_DEVICES_TASK_BY_ID") { // 获取任务
        std::string id = root.get("id", "").asString();
        onDeviceTaskGetById(msg_type, id);
    } else if (msg_type == "DEVICE_TASK_ADD") { // 添加任务
        std::string name = root.get("name", "").asString();
        std::string describe = root.get("describe", "").asString();
        std::string device_id = root.get("channelId", "").asString();
        std::string rtsp_url = root.get("rtspUrl", "").asString();
        std::string push_url = root.get("pushUrl", "").asString();
        onDeviceTaskAdd(msg_type, name, describe, device_id, rtsp_url, push_url);
    } else if (msg_type == "DEVICE_TASK_UPDATE") { // 更新任务
        std::string id = root.get("id", "").asString();
        std::string name = root.get("name", "").asString();
        std::string describe = root.get("describe", "").asString();
        std::string device_id = root.get("channelId", "").asString();
        std::string rtsp_url = root.get("rtspUrl", "").asString();
        std::string push_url = root.get("pushUrl", "").asString();
        onDeviceTaskUpdate(msg_type, id, name, describe, device_id, rtsp_url, push_url);
    } else if (msg_type == "DEVICE_TASK_REMOVE") { // 删除任务
        std::string id = root.get("id", "").asString();
        onDeviceTaskRemove(msg_type, id);
    } else if (msg_type == "GET_DEVICE_MESSAGE_LIST") {
        int32_t page = root.get("page", 1).asInt();
        int32_t size = root.get("size", 10).asInt();
        onDeviceGetMessageList(msg_type, page, size);
    } else if (msg_type == "DELETE_DEVICE_MESSAGE") {
        if (root["ids"].isArray()) {
            Json::Value arr = root["ids"];
            std::vector<std::string> vIds;
            for (auto& item : arr) {
                vIds.push_back(item.asString());
            }
            onDeviceRemoveMessage(msg_type, vIds);
        }
    } else if (msg_type == "START") {
        std::string task_id = root.get("id", "").asString();
        onDeviceStart(msg_type, task_id);
    } else if (msg_type == "STOP") {
        std::string task_id = root.get("id", "").asString();
        onDeviceStop(msg_type, task_id);
    } else if (msg_type == "CREATE_FACE_FOLDER") {
        onCreateFaceFolder(msg_type);
    } else if (msg_type == "UPDATE_FACE_FOLDER") {
        onUpdateFaceFolder(msg_type);
    } else if (msg_type == "REMOVE_FACE_FOLDER") {
    } else if (msg_type == "GET_NETWORK_CONFIG") {
        onGetNetworkConfig(msg_type);
    } else if (msg_type == "SET_NETWORK_CONFIG") {
        std::string name = root.get("name", "").asString();
        std::string address = root.get("address", "").asString();
        std::string netmask = root.get("mask", "").asString();
        std::istringstream iss(netmask);
        std::string octet;
        int cidr = 0;
        while (std::getline(iss, octet, '.')) {
            int num = std::stoi(octet);
            std::bitset<8> bits(num);
            
            // 统计连续1的个数
            for (int i = 7; i >= 0; --i) {
                if (bits[i] == 1) {
                    cidr++;
                } else {
                    // 遇到0就停止计数
                    break;
                }
            }
        }
        std::string gateway = root.get("gateway", "").asString();
        std::string dns = root.get("dns", "").asString();
        std::vector<std::string> dns_servers;
        dns_servers.push_back(dns);
        onSetNetworkConfig(msg_type, name, address, std::to_string(cidr), gateway, dns_servers);
    }
}

AX_VOID CBoxBuilder::onLogin(const std::string& type, const std::string& account, const std::string& password) {
    if (!Database::GetInstance()->CheckUser(account, password)) {
        SdkSendMessage(type.c_str(), "account or password is invalid.", 401, "{}", false);
        return;
    }

    m_isLogin = true;

    SdkSendMessage(type.c_str(), "login successfuly.", 200, "{}", false);
}

AX_VOID CBoxBuilder::onModifyPassword(const std::string& type, const std::string& account, const std::string& old_password, const std::string& new_password) {
    if (!Database::GetInstance()->ModifyPassword(account, old_password, new_password)) {
        SdkSendMessage(type.c_str(), "account or password is invalid.", 400, "{}", false);
        return;
    }

    SdkSendMessage(type.c_str(), "modify password successfuly.", 200, "{}", false);
}

AX_VOID CBoxBuilder::onLogout(const std::string& type) {
    m_isLogin = false;

    SdkSendMessage(type.c_str(), "logout successfuly.", 200, "{}", false);
}

AX_VOID CBoxBuilder::onBoxGetStatus(const std::string& type) {
    cpu_stat_result_t cpu;
    cpu_stat_t host_cpu_stat_ = {0};
    mem_stat_t host_cmm_stat_ = {0};
    mem_stat_t host_mem_stat_ = {0};
    mem_stat_t host_mmc_stat_ = {0};
    int host_temp = CSysUtils::GetCPUTemp();
    int host_cpu_usage = CSysUtils::GetCPUUsage(&host_cpu_stat_, &cpu);
    int host_cmm_usage = CSysUtils::GetCMMUsage(&host_cmm_stat_);
    int host_mem_usage = CSysUtils::GetMEMUsage(&host_mem_stat_);
    int host_npu_usage = CSysUtils::GetNPUUsage();
    CSysUtils::GetMMCUsage(&host_mmc_stat_, "/");

    // 创建basicList数组
    Json::Value basicList(Json::arrayValue);

    // 添加主板信息
    Json::Value mainBoard;
    mainBoard["name"] = "mainboard";
    mainBoard["cpu"] = host_cpu_usage;
    mainBoard["npu"] = host_npu_usage;
    mainBoard["cmm"] = host_cmm_usage;
    mainBoard["cmmTotal"] = host_cmm_stat_.total;
    mainBoard["cmmUsed"] = host_cmm_stat_.used;
    mainBoard["mem"] = host_mem_usage;
    mainBoard["memTotal"] = host_mem_stat_.total;
    mainBoard["memUsed"] = host_mem_stat_.used;
    mainBoard["temp"] = host_temp;
    basicList.append(mainBoard);

    // // 添加设备卡信息
    // for (int i = 0; i < device_list_.num; i++) {
    //     char name[32] = {0};
    //     sprintf(name, "card-%d", i + 1);
        
    //     Json::Value card;
    //     card["name"] = name;
    //     card["cpu"] = axcl_cpu_usage[i];
    //     card["npu"] = axcl_npu_usage[i];
    //     card["cmm"] = axcl_cmm_usage[i];
    //     card["cmmTotal"] = axcl_cmm_stat_[i].total;
    //     card["cmmUsed"] = axcl_cmm_stat_[i].used;
    //     card["mem"] = axcl_mem_usage[i];
    //     card["memTotal"] = axcl_mem_stat_[i].total;
    //     card["memUsed"] = axcl_mem_stat_[i].used;
    //     card["temp"] = axcl_temp[i];
    //     basicList.append(card);
    // }
    
    // 添加basic部分
    Json::Value basic;
    basic["name"] = "essential";
    basic["list"] = basicList;

    // 构建root对象
    Json::Value root;
    root["basic"] = basic;

    // 添加hard部分
    Json::Value hardList(Json::arrayValue);
    Json::Value disk;
    disk["id"] = 1;
    disk["used"] = host_mmc_stat_.used;
    disk["total"] = host_mmc_stat_.total;
    hardList.append(disk);
    
    Json::Value hard;
    hard["name"] = "hard-disk";
    hard["list"] = hardList;
    root["hard"] = hard;

    AX_CHAR szUID[32] = {0};
    CSysUtils::GetUID(szUID, 32);
    std::string ax_uid(szUID);
    size_t pos = ax_uid.find(' ');
    if (pos != std::string::npos) {
        ax_uid = ax_uid.substr(pos + 3);
    }

    AX_CHAR szDate[16] = {0};
    CElapsedTimer::GetLocalDate(szDate, 16, '-');
    AX_CHAR szTime[16] = {0};
    CElapsedTimer::GetLocalTime(szTime, 16, ':', AX_FALSE);
    AX_CHAR szDataTime[32] = {0};
    snprintf(szDataTime, 32, "%s %s", szDate, szTime);

    // 添加boardInfo部分
    Json::Value boardInfo;
    boardInfo["guid"] = ax_uid;
    boardInfo["autorized"] = "已授权";
    boardInfo["appVersion"] = AI_BOX_VERSION;
    boardInfo["boardVersion"] = CSysUtils::GetSdkVersion();
    boardInfo["time"] = szDataTime;
    
    Json::Value hostDisk;
    hostDisk["used"] = host_mmc_stat_.used;
    hostDisk["total"] = host_mmc_stat_.total;
    boardInfo["hostDisk"] = hostDisk;
    
    root["boardInfo"] = boardInfo;

    Json::FastWriter fastWriter;
    std::string msg = fastWriter.write(root);

    SdkSendMessage(type.c_str(), "success", 200, msg.c_str(), false);
}

AX_VOID CBoxBuilder::onBoxGetVersion(const std::string& type) {
    // after the installation is successful obtain the version number
    std::string pkg_name = "axaibox";
    std::string version_cmd = "dpkg-query -W -f='${Version}' " + pkg_name + " 2>&1";

    FILE *version_pipe = popen(version_cmd.c_str(), "r");
    std::stringstream version_stream;
    if (version_pipe) {
        char ver_buffer[128];

        while (fgets(ver_buffer, sizeof(ver_buffer), version_pipe) != nullptr) {
            version_stream << ver_buffer;
        }
        pclose(version_pipe);

        std::string installed_version = version_stream.str();
        printf("Installed version: %s\n", installed_version.c_str());
    }

    Json::Value root;
    root["company"] = "AiBox";
    root["appNumber"] = version_stream.str();
    root["appVersion"] = AI_BOX_VERSION;
    root["hardwareVersion"] = AI_BOX_VERSION;

    Json::FastWriter fastWriter;
    std::string msg = fastWriter.write(root);

    SdkSendMessage(type.c_str(), "success", 200, msg.c_str(), false);
}

AX_VOID CBoxBuilder::onBoxAppInstall(const std::string& type, const std::string& file_path) {
    // execute the installation command to capture the output
    std::string cmd = "dpkg -i " + file_path + " 2>&1";
    FILE *pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        SdkSendMessage(type.c_str(), "failed to execute install command.", 400, "{}", false);
        return;
    }

    // read the output during the installation process
    char buffer[128];
    std::stringstream output_stream;
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output_stream << buffer;
    }
    int ret_code = pclose(pipe);

    // delete the installation package whether it succeeds or fails
    if (remove(file_path.c_str()) == 0) {
        printf("Deb file deleted successfully.\n");
    } else {
        printf("Failed to delete deb file.\n");
    }

    // the result is returned to the web client
    if (ret_code == 0) {
        SdkSendMessage(type.c_str(), "app installed successfully.", 200, {}, false);
    } else {
        SdkSendMessage(type.c_str(), "app installation failed.", 400, (R"({"log":")" + output_stream.str() + R"("})").c_str(), false);
        return;
    }

    // restart your device
    system("reboot");
}

AX_VOID CBoxBuilder::onBoxFirmwareInstall(const std::string& type, const std::string& file_path) {
	SdkSendMessage(type.c_str(), "firmware installed successfully.", 200, "{}", false);

	// 1. copy to the var ota directory
	std::string cmd = "/usr/bin/mv " + file_path + " /var/ota/";
	system(cmd.c_str());

	// 2. execute the upgrade script
	system("/usr/bin/bootable.sh");

	// 3. restart your device
	system("reboot");
}

AX_VOID CBoxBuilder::onBoxRestartService(const std::string& type) {
    SdkSendMessage(type.c_str(), "restarting aibox service ...", 200, "{}", true);

    // perform an app service restart
    system("systemctl restart aibox.service");
}

AX_VOID CBoxBuilder::onBoxReboot(const std::string& type) {
    SdkSendMessage(type.c_str(), "rebooting aibox device ...", 200, "{}", true);

    // make sure all file systems are in sync
    sync();

    // perform a system reboot
    system("reboot");
}

AX_VOID CBoxBuilder::onBoxSyncSystemTime(const std::string& type, int32_t year, int32_t month, int32_t day, int32_t hour, int32_t minute, int32_t second) {
    // sync system time
    struct tm timeinfo = {};
    timeinfo.tm_year = year - 1900; // tm_year it was from 1900
    timeinfo.tm_mon = month - 1;    // tm_mon it s from 0
    timeinfo.tm_mday = day;
    timeinfo.tm_hour = hour;
    timeinfo.tm_min = minute;
    timeinfo.tm_sec = second;
    time_t newtime = mktime(&timeinfo);
	if (newtime == -1) {
		SdkSendMessage(type.c_str(), "failed to convert tm to time_t.", 400, "{}", false);
		return;
	}

	struct timeval tv;
	tv.tv_sec = newtime;
	tv.tv_usec = 0;

	if (settimeofday(&tv, nullptr) == -1) {
		SdkSendMessage(type.c_str(), "sync failed.", 400, "{}", false);
	} else {
		SdkSendMessage(type.c_str(), "sync success.", 200, "{}", false);
	}
}

AX_VOID CBoxBuilder::onDeviceGetList(const std::string& type, int32_t page, int32_t size, int32_t status, const std::string& name) {
    int32_t total = 0;
    std::vector<DEVICE_ITEM_T> list = Database::GetInstance()->GetDeviceList(page, size, status, name, total);

    Json::Value deviceList(Json::arrayValue);
    for (auto& item : list) {
        Json::Value deviceItem;
        deviceItem["id"] = item.device_id;
        deviceItem["name"] = item.device_name;
        deviceItem["describe"] = item.device_describe;
        deviceItem["url"] = item.rtsp_url;
        deviceItem["status"] = item.device_status;
        deviceItem["createTime"] = item.create_time;
        deviceItem["updateTime"] = item.update_time;
        deviceList.append(deviceItem);
    }

    Json::Value root;
    root["total"] = total;
    root["list"] = deviceList;

    Json::FastWriter fastWriter;
    std::string msg = fastWriter.write(root);

    SdkSendMessage(type.c_str(), "success", 200, msg.c_str(), false);
}

AX_VOID CBoxBuilder::onDeviceAdd(const std::string& type, const std::string& name, const std::string& describe, const std::string& rtsp_url) {
    auto online = checkRtspUrl(rtsp_url);
    auto now = std::chrono::system_clock::now();
    auto timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    AX_CHAR szDate[16] = {0};
    CElapsedTimer::GetLocalDate(szDate, 16, '-');
    AX_CHAR szTime[16] = {0};
    CElapsedTimer::GetLocalTime(szTime, 16, ':', AX_FALSE);
    AX_CHAR szDataTime[32] = {0};
    snprintf(szDataTime, 32, "%s %s", szDate, szTime);

    DEVICE_ITEM_T item;
    item.device_id = std::to_string(timestamp_ms);
    item.device_name = name;
    item.device_describe = describe;
    item.rtsp_url = rtsp_url;
    item.device_status = online ? 1 : 0;
    item.create_time = szDataTime;
    item.update_time = szDataTime;
    bool success = Database::GetInstance()->AddDevice(item);

    if (!online) {
        std::string err = "network to " + rtsp_url + " is down, please check network.";
        SdkSendMessage(type.c_str(), err.c_str(), 400, "{}", false);
        return;
    }

    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);

    m_mapDevice[getFreeDeviceID()] = item;
}

AX_VOID CBoxBuilder::onDeviceUpdate(const std::string& type, const std::string& id, const std::string& name, const std::string& describe, const std::string& rtsp_url) {
    AX_CHAR szDate[16] = {0};
    CElapsedTimer::GetLocalDate(szDate, 16, '-');
    AX_CHAR szTime[16] = {0};
    CElapsedTimer::GetLocalTime(szTime, 16, ':', AX_FALSE);
    AX_CHAR szDataTime[32] = {0};
    snprintf(szDataTime, 32, "%s %s", szDate, szTime);

    DEVICE_ITEM_T item = Database::GetInstance()->GetDeviceById(id);
    item.device_name = name;
    item.device_describe = describe;
    item.rtsp_url = rtsp_url;
    item.update_time = szDataTime;

    bool success = Database::GetInstance()->UpdateDevice(item);
    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);
}

AX_VOID CBoxBuilder::onDeviceRemove(const std::string& type, const std::string& id) {
    bool success = Database::GetInstance()->RemoveDevice(id);
    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);

    for (AX_S32 i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        auto& device = m_mapDevice[i];
        if (device.device_id == id) {
            device.device_id = "invalid";
            break;
        }
    }
}

AX_VOID CBoxBuilder::onDeviceTaskGetList(const std::string& type, int32_t page, int32_t size, int32_t status, const std::string& name) {
    int32_t total = 0;
    std::vector<DEVICE_TASK_ITEM_T> list = Database::GetInstance()->GetDeviceTaskList(page, size, status, name, total);

    Json::Value deviceTaskList(Json::arrayValue);
    for (auto& item : list) {
        Json::Value taskItem;
        taskItem["id"] = item.task_id;
        taskItem["name"] = item.task_name;
        taskItem["describe"] = item.task_describe;
        taskItem["channelId"] = item.device_id;
        taskItem["rtspUrl"] = item.rtsp_url;
        taskItem["pushUrl"] = item.push_url;
        taskItem["status"] = item.task_status;
        taskItem["createTime"] = item.create_time;
        taskItem["updateTime"] = item.update_time;
        deviceTaskList.append(taskItem);
    }

    Json::Value root;
    root["total"] = total;
    root["list"] = deviceTaskList;

    Json::FastWriter fastWriter;
    std::string msg = fastWriter.write(root);

    SdkSendMessage(type.c_str(), "success", 200, msg.c_str(), false);
}

AX_VOID CBoxBuilder::onDeviceTaskGetById(const std::string& type, const std::string& id) {
    DEVICE_TASK_ITEM_T item = Database::GetInstance()->GetDeviceTaskById(id);

    Json::Value deviceTaskList(Json::arrayValue);
    Json::Value taskItem;
    taskItem["id"] = item.task_id;
    taskItem["name"] = item.task_name;
    taskItem["describe"] = item.task_describe;
    taskItem["channelId"] = item.device_id;
    taskItem["rtspUrl"] = item.rtsp_url;
    taskItem["pushUrl"] = item.push_url;
    taskItem["status"] = item.task_status;
    taskItem["createTime"] = item.create_time;
    taskItem["updateTime"] = item.update_time;
    deviceTaskList.append(taskItem);

    Json::Value root;
    root["total"] = 1;
    root["list"] = deviceTaskList;

    Json::FastWriter fastWriter;
    std::string msg = fastWriter.write(root);

    SdkSendMessage(type.c_str(), "success", 200, msg.c_str(), false);
}

AX_VOID CBoxBuilder::onDeviceTaskAdd(const std::string& type, const std::string& name, const std::string& describe, const std::string& device_id, const std::string& rtsp_url, const std::string& push_url) {
    auto online = checkRtspUrl(rtsp_url);
    auto now = std::chrono::system_clock::now();
    auto timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    AX_CHAR szDate[16] = {0};
    CElapsedTimer::GetLocalDate(szDate, 16, '-');
    AX_CHAR szTime[16] = {0};
    CElapsedTimer::GetLocalTime(szTime, 16, ':', AX_FALSE);
    AX_CHAR szDataTime[32] = {0};
    snprintf(szDataTime, 32, "%s %s", szDate, szTime);

    DEVICE_TASK_ITEM_T item;
    item.task_id = std::to_string(timestamp_ms);
    item.task_name = name;
    item.task_describe = describe;
    item.device_id = device_id;
    item.rtsp_url = rtsp_url;
    item.push_url= push_url;
    item.task_status = 0;
    item.create_time = szDataTime;
    item.update_time = szDataTime;
    bool success = Database::GetInstance()->AddDeviceTask(item);

    if (!online) {
        std::string err = "network to " + rtsp_url + " is down, please check network.";
        SdkSendMessage(type.c_str(), err.c_str(), 400, "{}", false);
        return;
    }

    m_mapTask[getFreeTaskID()] = item;

    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);
}

AX_VOID CBoxBuilder::onDeviceTaskUpdate(const std::string& type, const std::string& id, const std::string& name, const std::string& describe, const std::string& device_id, const std::string& rtsp_url, const std::string& push_url) {
    AX_CHAR szDate[16] = {0};
    CElapsedTimer::GetLocalDate(szDate, 16, '-');
    AX_CHAR szTime[16] = {0};
    CElapsedTimer::GetLocalTime(szTime, 16, ':', AX_FALSE);
    AX_CHAR szDataTime[32] = {0};
    snprintf(szDataTime, 32, "%s %s", szDate, szTime);

    DEVICE_TASK_ITEM_T item = Database::GetInstance()->GetDeviceTaskById(id);
    item.task_name = name;
    item.task_describe = describe;
    item.device_id = device_id;
    item.rtsp_url = rtsp_url;
    item.push_url = push_url;
    item.update_time = szDataTime;

    bool success = Database::GetInstance()->UpdateDeviceTask(item);

    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);
}

AX_VOID CBoxBuilder::onDeviceTaskRemove(const std::string& type, const std::string& id) {
    bool success = Database::GetInstance()->RemoveDeviceTask(id);
    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);

    // remove the stream
    SdkRemoveDevice(id.c_str());
    for (AX_S32 i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        auto& item = m_mapTask[i];
        if (item.task_id == id) {
            item.task_id = "invalid";
            break;
        }
    }
}

AX_VOID CBoxBuilder::onDeviceGetMessageList(const std::string& type, int32_t page, int32_t size) {
    int32_t total = 0;
    std::vector<DEVICE_MESSAGE_ITEM_T> list = Database::GetInstance()->GetDeviceMessageList(page, size, total);

    Json::Value deviceMessageList(Json::arrayValue);
    for (auto& item : list) {
        Json::Value messageItem;
        messageItem["id"] = item.device_id;
        messageItem["name"] = item.device_name;
        messageItem["path"] = item.image_path;
        messageItem["type"] = item.message_type;
        messageItem["content"] = item.message_content;
        messageItem["createTime"] = item.create_time;
        deviceMessageList.append(messageItem);
    }

    Json::Value root;
    root["total"] = total;
    root["list"] = deviceMessageList;

    Json::FastWriter fastWriter;
    std::string msg = fastWriter.write(root);

    SdkSendMessage(type.c_str(), "success", 200, msg.c_str(), false);
}

AX_VOID CBoxBuilder::onDeviceRemoveMessage(const std::string& type, const std::vector<std::string> ids) {
    bool success = Database::GetInstance()->RemoveDeviceMessage(ids);
    SdkSendMessage(type.c_str(), success?"sucess":"failed", success?200:400, "{}", false);
}

AX_VOID CBoxBuilder::onDeviceStart(const std::string& type, const std::string& id) {
    DEVICE_TASK_ITEM_T item = Database::GetInstance()->GetDeviceTaskById(id);
    item.task_status = 1;
    bool success = Database::GetInstance()->UpdateDeviceTask(item);

    for (AX_S32 i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        auto& item = m_mapTask[i];
        if (item.task_id == id && item.task_status == 0) {
            item.task_status = 1;
            startStream(i, item.rtsp_url);
            CTaskManager::GetInstance()->MapChannelIDToTaskID(i, item.task_id);
            SdkAddDevice(item.task_id.c_str());
            break;
        }
    }

    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);
}

AX_VOID CBoxBuilder::onDeviceStop(const std::string& type, const std::string& id) {
    DEVICE_TASK_ITEM_T item = Database::GetInstance()->GetDeviceTaskById(id);
    item.task_status = 0;

    bool success = Database::GetInstance()->UpdateDeviceTask(item);

    for (AX_S32 i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        auto& item = m_mapTask[i];
        if (item.task_id == id && item.task_status == 1) {
            item.task_status = 0;
            CTaskManager::GetInstance()->UnMapChannelIDToTaskID(i);
            SdkRemoveDevice(id.c_str());
            stopStream(i);
            break;
        }
    }

    SdkSendMessage(type.c_str(), success ? "sucess" : "failed", success ? 200 : 400, "{}", false);
}

AX_VOID CBoxBuilder::onCreateFaceFolder(const std::string& type) {

}

AX_VOID CBoxBuilder::onUpdateFaceFolder(const std::string& type) {

}

AX_VOID CBoxBuilder::onRemoveFaceFolder(const std::string& type) {

}

AX_VOID CBoxBuilder::onGetFaceFolderList(const std::string& type) {

}

AX_VOID CBoxBuilder::onCreateFace(const std::string& type) {

}

AX_VOID CBoxBuilder::onUpdateFace(const std::string& type) {

}

AX_VOID CBoxBuilder::onRemoveFace(const std::string& type) {

}

AX_VOID CBoxBuilder::onGetFaceList(const std::string& type) {

}

AX_VOID CBoxBuilder::onGetNetworkConfig(const std::string& type) {
    auto configs = CCommonUtils::GetNetworkInfo();

    Json::Value arr(Json::arrayValue);
    for (const auto& config : configs) {
        Json::Value item;
        item["name"] = config.name;
        item["dhcp"] = config.isDHCP;
        item["address"] = config.ip;
        item["mask"] = config.netmask;
        item["gateway"] = config.gateway;
        item["dns"] = "";
        item["mac"] = CCommonUtils::GetMacAddress(config.name);
        arr.append(item);
    }

    Json::Value root;
    root["list"] = arr;

    Json::FastWriter fastWriter;
    std::string msg = fastWriter.write(root);
    printf("Network Config: %s\n", msg.c_str());

    SdkSendMessage(type.c_str(), "success", 200, msg.c_str(), false);
}

AX_VOID CBoxBuilder::onSetNetworkConfig(const std::string& type, const std::string& interface, const std::string& ip, const std::string& netmask, const std::string& gateway, const std::vector<std::string>& dns_servers) {
    if (!CCommonUtils::SetStaticIP(interface, ip, netmask, gateway, dns_servers)) {
        SdkSendMessage(type.c_str(), "failed to set network config.", 400, "{}", false);
        return;
    }

    SdkSendMessage(type.c_str(), "success", 200, "{}", false);
}

AX_BOOL CBoxBuilder::startStream(AX_S32 id, const std::string url) {
    auto streamConfig = CBoxConfig::GetInstance()->GetStreamConfig();
    auto fbc = CBoxConfig::GetInstance()->GetCompressConfig();
    auto detCfg = CBoxConfig::GetInstance()->GetDetectConfig();

    STREAMER_ATTR_T stAttr;
    stAttr.strPath = url;
    stAttr.nMaxWidth = streamConfig.nMaxGrpW;
    stAttr.nMaxHeight = streamConfig.nMaxGrpH;
    stAttr.nCookie = id;
    stAttr.bLoop = AX_TRUE;

    stAttr.nForceFps = streamConfig.nDefaultFps;
    stAttr.nMaxSendNaluIntervalMilliseconds = CBoxConfig::GetInstance()->GetUTConfig().nMaxSendNaluIntervalMilliseconds;

    auto streamHandler = CStreamerFactory::GetInstance()->CreateHandler(stAttr.strPath);
    if (!streamHandler->Init(stAttr)) {
        return AX_FALSE;
    }

    {
        STREAMER_INFO_T stInfo;
        {
            printf("+++ get stream info fps: %d ...\n", stInfo.nFps);
            stInfo = streamHandler->GetStreamInfo();
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            printf("--- get stream info fps: %d ...\n", stInfo.nFps);
        } while (stInfo.nFps == 0);

        VDEC_ATTR_T tGrpAttr;
        tGrpAttr.enCodecType = stInfo.eVideoType;
        tGrpAttr.nWidth = ALIGN_UP(streamConfig.nMaxGrpW, 16);  /* H264 MB 16x16 */
        tGrpAttr.nHeight = ALIGN_UP(streamConfig.nMaxGrpH, 16); /* H264 MB 16x16 */

        if (0 == streamConfig.nDefaultFps || STREAM_TYPE_E::RTSP == stInfo.eStreamType) {
            /* if default fps is 0 or RTSP, fps is parsed by streamer */
            tGrpAttr.nFps = stInfo.nFps;
        } else {
            /* use configured fps for file streamer */
            tGrpAttr.nFps = streamConfig.nDefaultFps;
        }

        if (STREAM_TYPE_E::FILE == stInfo.eStreamType) {
            /* TODO: debug specified fps for VO module */
            char name[32];
            sprintf(name, "VDEC_GRP%d_DECODED_FPS", id);
            const char *env = getenv(name);
            if (env) {
                tGrpAttr.nFps = atoi(env);
            }
        }

        tGrpAttr.bPrivatePool = (2 == streamConfig.nUserPool) ? AX_TRUE : AX_FALSE;

        if (STREAM_TYPE_E::RTSP == stInfo.eStreamType) {
            /* RTSP: always preview + frame mode */
            tGrpAttr.enDecodeMode = AX_VDEC_DISPLAY_MODE_PREVIEW;
            tGrpAttr.enInputMode = AX_VDEC_INPUT_MODE_FRAME;
            tGrpAttr.nMaxStreamBufSize = tGrpAttr.nWidth * tGrpAttr.nHeight * 3 / 2;
        } else {
            /* FILE: playback + frame or stream mode according configuration */
            tGrpAttr.enDecodeMode = AX_VDEC_DISPLAY_MODE_PLAYBACK;
            if (0 == streamConfig.nInputMode) {
                tGrpAttr.enInputMode = AX_VDEC_INPUT_MODE_FRAME;
                tGrpAttr.nMaxStreamBufSize = tGrpAttr.nWidth * tGrpAttr.nHeight * 3 / 2;
            } else {
                tGrpAttr.enInputMode = AX_VDEC_INPUT_MODE_STREAM;
                tGrpAttr.nMaxStreamBufSize = streamConfig.nMaxStreamBufSize;
            }
        }

        for (AX_U32 j = 0; j < MAX_VDEC_CHN_NUM; ++j) {
            VDEC_CHN_ATTR_T &tChnAttr = tGrpAttr.stChnAttr[j];
            switch (j) {
                case VDEC_CHN0:
                    /* pp0 disable, because scaler is not support */
                    tChnAttr.bEnable = AX_FALSE;
                    break;
                case DISPVO_CHN:
                    /* pp1 scaler max. 4096x2160 */
                    tChnAttr.bEnable = AX_TRUE;
                    tChnAttr.bLinked = AX_TRUE;
                    tChnAttr.stAttr.u32PicWidth = m_disp->GetVideoLayout()[0].u32Width;
                    tChnAttr.stAttr.u32PicHeight = m_disp->GetVideoLayout()[0].u32Height;
                    tChnAttr.stAttr.u32FrameStride = ALIGN_UP(tChnAttr.stAttr.u32PicWidth, VDEC_STRIDE_ALIGN);
                    if (0 == streamConfig.nLinkMode) {
                        tChnAttr.stAttr.u32OutputFifoDepth = streamConfig.nChnDepth[j];
                    } else {
                        tChnAttr.stAttr.u32OutputFifoDepth = 0;
                    }
                    tChnAttr.stAttr.enOutputMode = AX_VDEC_OUTPUT_SCALE;
                    tChnAttr.stAttr.enImgFormat = AX_FORMAT_YUV420_SEMIPLANAR;
                    tChnAttr.stAttr.stCompressInfo.enCompressMode = (AX_COMPRESS_MODE_E)(fbc.nMode);
                    if (AX_COMPRESS_MODE_LOSSY == fbc.nMode) {
                        tChnAttr.stAttr.stCompressInfo.u32CompressLevel = fbc.nLv;
                    }
                    break;
                case DETECT_CHN:
                    /* pp2 scaler max. 1920x1080 */
                    tChnAttr.bEnable = (detCfg.bEnable ? AX_TRUE : AX_FALSE);
                    if (tChnAttr.bEnable) {
                        tChnAttr.bLinked = AX_FALSE; /* detect chn is not linked to vo */
                        tChnAttr.stAttr.u32PicWidth = detCfg.nW;
                        tChnAttr.stAttr.u32PicHeight = detCfg.nH;
                        tChnAttr.stAttr.u32FrameStride = ALIGN_UP(tChnAttr.stAttr.u32PicWidth, VDEC_STRIDE_ALIGN);
                        tChnAttr.stAttr.u32OutputFifoDepth = streamConfig.nChnDepth[j];
                        tChnAttr.stAttr.enOutputMode = AX_VDEC_OUTPUT_SCALE;
                        tChnAttr.stAttr.enImgFormat = AX_FORMAT_YUV420_SEMIPLANAR;
                        tChnAttr.stAttr.stCompressInfo.enCompressMode = AX_COMPRESS_MODE_NONE;
#ifdef __VDEC_PP_FRAME_CTRL__
                        if (detCfg.nSkipRate > 1) {
                            tChnAttr.stAttr.stOutputFrmRate.bFrmRateCtrl = AX_TRUE;
                            tChnAttr.stAttr.stOutputFrmRate.f32DstFrmRate = stInfo.nFps * 1.0 / detCfg.nSkipRate;
                        }
#endif
                    }
                    break;
                default:
                    break;
            }
        }

        if (!m_mapVDecoder[id]->ResetGrpAttr(tGrpAttr)) {
            LOG_M_E(TAG, "set group [%d] attr failed", id);
            return AX_FALSE;
        }
    }

    auto tGrpAttr1 = m_mapVDecoder[id]->GetAttr();
    for (AX_U32 j = 0; j < MAX_VDEC_CHN_NUM; ++j) {
        if (!tGrpAttr1.stChnAttr[j].bEnable) {
            continue;
        }

        auto &stChn = tGrpAttr1.stChnAttr[j].stAttr;
        AX_U32 nBlkSize = CVideoDecoder::GetBlkSize(stChn.u32PicWidth, stChn.u32PicHeight, tGrpAttr1.enCodecType,
                                                    &stChn.stCompressInfo, stChn.enImgFormat);

        if (tGrpAttr1.bPrivatePool) {
            /* fixme: we should calculate blksize by SPS such as sps.frame_cropping_flags */
            stChn.u32FrameBufSize = nBlkSize;
            stChn.u32FrameBufCnt = streamConfig.nChnDepth[j];
            m_mapVDecoder[id]->SetChnAttr(j, stChn);
            continue;
        }
        if (0 == streamConfig.nUserPool) {
            CAXPoolManager::GetInstance()->AddBlockToFloorPlan(nBlkSize, streamConfig.nChnDepth[j]);
            LOG_M_N(TAG, "VDEC vdGrp %d vdChn %d blkSize %d blkCount %d", id, j, nBlkSize, streamConfig.nChnDepth[j]);
        } else {
            if (!m_mapVDecoder[id]->AttachPool((AX_VDEC_CHN)j, m_pool[id])) {
                LOG_M_N(TAG, "AttachPool fail\n");
                return AX_FALSE;
            }
        }
    }

    m_mapStreamer[id] = std::move(streamHandler);

    m_mapStreamer[id]->RegObserver(m_mapVDecoder[id].get());
    thread t([](IStreamHandler *p) { p->Start(); }, m_mapStreamer[id].get());
    t.join();

    LOG_M_C(TAG, "play stream %d: %s", id, stAttr.strPath.c_str());

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::stopStream(AX_S32 id) {
    if (id >= 0 && id < MAX_DECODE_STREAM_COUNT) {
        auto &stream = m_mapStreamer[id];
        STREAMER_STAT_T stStat;
        if (stream && stream->QueryStatus(stStat) && stStat.bStarted) {
            stream->UnRegObserver(m_mapVDecoder[id].get());

            thread t([](IStreamHandler *p) { p->Stop(); }, stream.get());
            t.join();

            stream->DeInit();
            stream = nullptr;

            LOG_M_C(TAG, "stop stream id: %d, successfuly.", id);
        }
    }

    return AX_TRUE;
}

AX_S32 CBoxBuilder::getFreeTaskID() {
    for (AX_S32 i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        const auto& item = m_mapTask[i];
        if (item.task_id == "invalid") {
            return i;
        }
    }

    return -1;
}

AX_S32 CBoxBuilder::getFreeDeviceID() {
    for (AX_S32 i = 0; i < MAX_DECODE_STREAM_COUNT; ++i) {
        const auto& item = m_mapDevice[i];
        if (item.device_id == "invalid") {
            return i;
        }
    }

    return -1;
}

extern int ping4(const char* ip, int timeout);
AX_BOOL CBoxBuilder::checkRtspUrl(const std::string& url) {
    if (std::string::npos != url.find(".mp4")) {
        // 文件存在判断
        std::ifstream file(url);
        if (!file.is_open()) {
            return AX_FALSE;
        }
        file.close();
        return AX_TRUE;
    }

    if (std::string::npos == url.find("rtsp:")) {
        return AX_FALSE;
    }

    if (std::string::npos == url.find("192.168")) {
        return AX_FALSE;
    }

    if (0 != ping4(url.c_str(), 2 /* seconds */)) {
        LOG_M_E(TAG, "network to %s is down, please check network", url.c_str());
        return AX_FALSE;
    }

    return AX_TRUE;
}

AX_VOID CBoxBuilder::updateTaskStatus(const std::string& id, int32_t status) {
    auto item = Database::GetInstance()->GetDeviceTaskById(id);
    if (item.task_status != status) {
        item.task_status = status;
        Database::GetInstance()->UpdateDeviceTask(item);
    }
}

#if defined(__RECORD_VB_TIMESTAMP__)
AX_VOID CBoxBuilder::AllocTimestampBufs(AX_VOID) {
    m_arrTimestampMods.clear();

    AX_U32 nBufNum = 0;
    const char *env = getenv("TIMESTAMP_APP_BUF_NUM");
    if (env) {
        nBufNum = atoi(env);
    }

    if (0 == nBufNum) {
        return;
    }

    for (AX_U32 i = 0; i < m_nDecodeGrpCount; ++i) {
        VDEC_GRP_ATTR_T stAttr;
        m_vdec->GetGrpAttr(i, stAttr);

        for (AX_U32 j = 0; j < MAX_VDEC_CHN_NUM; ++j) {
            if (!stAttr.bChnEnable[j]) {
                continue;
            }

            AX_MOD_INFO_T m = {AX_ID_USER, (AX_S32)i, (AX_S32)j};
            (AX_VOID) CTimestampHelper::AllocTimestampBuf(m, nBufNum);
            m_arrTimestampMods.push_back(m);
        }
    }
}

AX_VOID CBoxBuilder::FreeTimestampBufs(AX_VOID) {
    for (auto &&m : m_arrTimestampMods) {
        CTimestampHelper::FreeTimestampBuf(m);
    }

    m_arrTimestampMods.clear();
}
#endif