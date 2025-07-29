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
#include <algorithm>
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
#include "json.h"

#define TAG "AIBOX"
using namespace std;

#define VDEC_CHN0 0
#define VDEC_CHN1 1
#define VDEC_CHN2 2
#define DISPVO_CHN VDEC_CHN1
#define DETECT_CHN VDEC_CHN2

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

    for (auto& m : streamConfig.v) {
        DEVICE_ITEM_T device;
        device.rtsp_url = m;
        m_arrDevice.push_back(device);
    }

    /* [3]: Check env */
    // m_arrDevice = Database::GetInstance()->GetDeviceList();
    m_currDeviceCount = m_arrDevice.size();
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
    BOX_APP_SYS_ATTR_T tSysAttr{.nMaxGrp = (AX_U32)m_currDeviceCount};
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
    // // init loong rtc sdk
    // AX_CHAR szUID[32] = {0};
    // if (!CSysUtils::GetUID(szUID, 32)) {
    //     return AX_FALSE;
    // }
    // std::string ax_uid(szUID);
    // size_t pos = ax_uid.find(' ');
    // if (pos != std::string::npos) {
    //     ax_uid = ax_uid.substr(pos + 3);
    // }
    // SdkConfig config;
    // sprintf(config.uid, "%s", ax_uid.c_str());
    // m_rtcCallback.OnMessage = [](const char* type, const uint8_t* data, const uint32_t size, void* pContext, bool online) {
    //     CBoxBuilder *builder = (CBoxBuilder*)pContext;
    //     if (builder) {
    //         builder->OnSignalMessage(type, reinterpret_cast<const char*>(data), size, pContext, online);
    //     }
    // };
    // if (!SdkInit(&config, &m_rtcCallback, this)) {
    //     LOG_M_E(TAG, "init webrtc failed.");
    //     return AX_FALSE;
    // }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitDatabase() {
    Database *pDatabase = Database::GetInstance();
    if (pDatabase && !pDatabase->Init("./aibox.db")) {
        LOG_MM_E(TAG, "init database failed.");
        return AX_FALSE;
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::InitStreamer(const STREAM_CONFIG_T &streamConfig) {
    for (size_t i = 0; i < m_currDeviceCount; ++i) {
        auto device = m_arrDevice[i];

        STREAMER_ATTR_T stAttr;
        stAttr.strPath = device.rtsp_url;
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

        if (!streamHandler->Init(stAttr)) {
            return AX_FALSE;
        }

        m_mapStreamer.emplace(i, std::move(streamHandler));

        LOG_M_C(TAG, "stream %d: %s", i, stAttr.strPath.c_str());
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
        } else {
            LOG_M_E(TAG, "%s: >>>>>>>>>>>>>>>> DISP module is disabled <<<<<<<<<<<<<<<<<<<<<", __func__);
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
            if (m.second) {
                if (!m.second->Start()) {
                    return AX_FALSE;
                }
            }
        }

        for (auto &m : m_mapSataWritter) {
            if (m.second) {
                if (!m.second->Start()) {
                    return AX_FALSE;
                }
            }
        }

        for (auto &m : m_mapStreamer) {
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
    LOG_M_C(TAG, "%s: >>>>>>>>>>>>>>>> +++ <<<<<<<<<<<<<<<<<<<<<", __func__);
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
    LOG_M_C(TAG, "%s: >>>>>>>>>>>>>>>> --- <<<<<<<<<<<<<<<<<<<<<", __func__);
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
    LOG_M_C(TAG, "%s: >>>>>>>>>>>>>>>> +++ <<<<<<<<<<<<<<<<<<<<<", __func__);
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

    // for (AX_U32 i = 0; i < nCount; ++i) {
    //     if (m_mapVencObserver[i]) {
    //         m_mapDispatcher[i]->UnRegObserver(m_mapVencObserver[i].get());
    //     }

    //     if (m_jpegEncoder) {
    //         m_mapDispatcher[i]->UnRegJpegStage(m_jpegEncoder.get());
    //     }
    // }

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

    LOG_M_C(TAG, "%s: >>>>>>>>>>>>>>>> --- <<<<<<<<<<<<<<<<<<<<<", __func__);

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
    LOG_M_C(TAG, "Received signal message type: %s, msg: %s, online: %s", type, msg, (online ? "true" : "false"));

    std::string message;
	if (msg == nullptr || size == 0) {
		message = "{}";
	} else {
		message = std::string(msg, size);
	}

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
    } else if (msg_type == "LOGOUT") {
        onLogout(msg_type);
    }

    if (!m_isLogin) {
        SdkSendMessage(type, "please login first", 400, "{}", online);
        return;
    }

    if (msg_type == "POST_PASSWORD") {
        std::string account = root.get("account", "").asString();
        std::string old_password = root.get("old_password", "").asString();
        std::string new_password = root.get("new_password", "").asString();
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
    } else if (msg_type == "GET_DEVICES_LIST") {
        onDeviceGetList(msg_type);
    } else if (msg_type == "DEVICE_ADD") {
        onDeviceAdd(msg_type);
    } else if (msg_type == "DEVICE_UPDATE") {
        onDeviceUpdate(msg_type);
    } else if (msg_type == "DEVICE_REMOVE") {
        onDeviceRemove(msg_type);
    } else if (msg_type == "GET_DEVICE_MESSAGE_LIST") {
        onDeviceGetMessageList(msg_type);
    } else if (msg_type == "DELETE_DEVICE_MESSAGE") {
        onDeviceRemoveMessage(msg_type);
    } else if (msg_type == "START") {
        onDeviceStart(msg_type);
    } else if (msg_type == "STOP") {
        onDeviceStop(msg_type);
    } else if (msg_type == "CREATE_FACE_FOLDER") {
        onCreateFaceFolder(msg_type);
    } else if (msg_type == "UPDATE_FACE_FOLDER") {
        onUpdateFaceFolder(msg_type);
    } else if (msg_type == "REMOVE_FACE_FOLDER") {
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
    CElapsedTimer::GetLocalTime(szTime, 16);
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

AX_VOID CBoxBuilder::onDeviceGetList(const std::string& type) {

}

AX_VOID CBoxBuilder::onDeviceAdd(const std::string& type) {

}

AX_VOID CBoxBuilder::onDeviceUpdate(const std::string& type) {

}

AX_VOID CBoxBuilder::onDeviceRemove(const std::string& type) {

}

AX_VOID CBoxBuilder::onDeviceGetMessageList(const std::string& type) {

}

AX_VOID CBoxBuilder::onDeviceRemoveMessage(const std::string& type) {

}

AX_VOID CBoxBuilder::onDeviceStart(const std::string& type) {

}

AX_VOID CBoxBuilder::onDeviceStop(const std::string& type) {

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

AX_BOOL CBoxBuilder::insertStream(AX_S32 vdGrp, const std::string url) {
    CBoxConfig *pConfig = CBoxConfig::GetInstance();
    if (!pConfig) {
        return AX_FALSE;
    }

    STREAM_CONFIG_T streamConfig = pConfig->GetStreamConfig();
    DETECT_CONFIG_T detectConfig = pConfig->GetDetectConfig();
    DISPVO_CONFIG_T dispVoConfig = pConfig->GetDispVoConfig("DISPC");
    DISPVO_CONFIG_T dispVoConfig_1 = pConfig->GetDispVoConfig("DISPC1");

    if (!initOneStreamer(vdGrp, url, streamConfig)) {
        return AX_FALSE;
    }

    if (!initOneVenc(vdGrp, streamConfig)) {
        return AX_FALSE;
    }

    AX_U32 nDispType = 2;
    if (dispVoConfig_1.nDevId != -1) {
        nDispType = dispVoConfig_1.nDispType;
    }
    if (!initOneDispatcher(vdGrp, dispVoConfig.strBmpPath, nDispType)) {
        return AX_FALSE;
    }

    if (!initOneDetector(vdGrp, detectConfig)) {
        return AX_FALSE;
    }

    if (!initOneDecoder(vdGrp, streamConfig)) {
        return AX_FALSE;
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::removeStream(AX_S32 vdGrp) {
    if (m_mapSataWritter[vdGrp]) {
        m_mapStreamer[vdGrp]->UnRegObserver(m_mapSataWritter[vdGrp].get());
    }

    if (m_mapVDecoder[vdGrp]) {
        m_mapStreamer[vdGrp]->UnRegObserver(m_mapVDecoder[vdGrp].get());
    }

    if (m_mapDispatchObserver[vdGrp]) {
        m_mapVDecoder[vdGrp]->UnRegisterObserver(DISPVO_CHN, m_mapDispatchObserver[vdGrp].get());
    }

    if (m_mapDetectObserver[vdGrp]) {
        m_mapVDecoder[vdGrp]->UnRegisterObserver(DETECT_CHN, m_mapDetectObserver[vdGrp].get());
    }

    if (m_mapVencObserver[vdGrp]) {
        m_mapDispatcher[vdGrp]->UnRegObserver(m_mapVencObserver[vdGrp].get());
    }

    if (m_dispObserver) {
        m_mapDispatcher[vdGrp]->UnRegObserver(m_dispObserver.get());
    }

    if (m_dispObserverSecondary) {
        m_mapDispatcher[vdGrp]->UnRegObserver(m_dispObserverSecondary.get());
    }

    m_mapDispatcher[vdGrp]->Clear();

    if (m_mapDetect[vdGrp]) {
        m_mapDetect[vdGrp]->Clear();
    }

    if (m_mapStreamer[vdGrp]) {
        STREAMER_STAT_T stStat;
        if (m_mapStreamer[vdGrp]->QueryStatus(stStat) && stStat.bStarted) {
            std::thread t([](IStreamHandler *p) { p->Stop(); }, m_mapStreamer[vdGrp].get());
            if (t.joinable()) {
                t.join();
            }
        }
    }

    if (m_mapStreamer[vdGrp]) {
        m_mapStreamer[vdGrp]->Stop();
    }

    if (m_mapSataWritter[vdGrp]) {
        m_mapSataWritter[vdGrp]->Stop();
    }

    if (m_mapDetect[vdGrp]) {
        m_mapDetect[vdGrp]->Stop();
    }

    if (m_mapVEncoder[vdGrp]) {
        m_mapVEncoder[vdGrp]->Stop();
    }

    if (m_mapDispatcher[vdGrp]) {
        m_mapDispatcher[vdGrp]->Stop();
    }

    if (m_mapVDecoder[vdGrp]) {
        m_mapVDecoder[vdGrp]->Stop();
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::initOneStreamer(AX_S32 vdGrp, const std::string& url, const STREAM_CONFIG_T& streamConfig) {
    STREAMER_ATTR_T stAttr;
    stAttr.strPath = url;
    stAttr.nMaxWidth = streamConfig.nMaxGrpW;
    stAttr.nMaxHeight = streamConfig.nMaxGrpH;
    stAttr.nCookie = vdGrp;
    stAttr.bLoop = AX_TRUE;

    stAttr.nForceFps = streamConfig.nDefaultFps;
    stAttr.nMaxSendNaluIntervalMilliseconds = CBoxConfig::GetInstance()->GetUTConfig().nMaxSendNaluIntervalMilliseconds;

    auto streamHandler = CStreamerFactory::GetInstance()->CreateHandler(stAttr.strPath);
    if (!streamHandler) {
        return AX_FALSE;
    }

    if (!streamHandler->Init(stAttr)) {
        return AX_FALSE;
    }

    m_mapStreamer.emplace(vdGrp, std::move(streamHandler));

    LOG_M_C(TAG, "stream %d: %s", vdGrp, stAttr.strPath.c_str());

    if (!streamConfig.strSataPath.empty()) {
        STREAM_RECORD_ATTR_T stAttr = {(AX_U32)vdGrp, streamConfig.nSataFileSize, streamConfig.nMaxSpaceSize, streamConfig.strSataPath};
        auto streamRecorder = make_unique<CStreamRecorder>();
        if (!streamRecorder) {
            return AX_FALSE;
        }

        if (!streamRecorder->Init(stAttr)) {
            return AX_FALSE;
        }

        m_mapStreamer[vdGrp]->RegObserver(streamRecorder.get());

        m_mapSataWritter.emplace(vdGrp, std::move(streamRecorder));
    }

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::initOneVenc(AX_S32 vdGrp, const STREAM_CONFIG_T& streamConfig) {
    VIDEO_CONFIG_T tConfig;
    do {
        const STREAMER_INFO_T &stInfo = m_mapStreamer[vdGrp]->GetStreamInfo();
        tConfig.nChannel = vdGrp + 1;
        tConfig.ePayloadType = PT_H264;
        tConfig.nGOP = stInfo.nFps==0 ? 30 : stInfo.nFps;
        tConfig.fFramerate = stInfo.nFps==0 ? 30 : stInfo.nFps;
        tConfig.nWidth = streamConfig.nChnW[DETECT_CHN];
        tConfig.nHeight = streamConfig.nChnH[DETECT_CHN];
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


        m_mapVencObserver[vdGrp] = CObserverMaker::CreateObserver<CVencObserver>(pEncoder.get());

        /* register rtsp  */
        m_mapRtspObserver[vdGrp] = CObserverMaker::CreateObserver<CAXRtspObserver>(CAXRtspServer::GetInstance());
        pEncoder->RegObserver(m_mapRtspObserver[vdGrp].get()); // register each rtsp observer to each encoder instance 

        m_mapVEncoder.emplace(vdGrp, std::move(pEncoder));
    } while (0);

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::initOneDispatcher(AX_S32 vdGrp, const string &strFontPath, AX_U32 nDispType) {
    auto dispatcher = make_unique<CDispatcher>();
    if (!dispatcher) {
        LOG_M_E(TAG, "%s: create dispatcher %d instance fail", __func__, vdGrp);
        return AX_FALSE;
    } else {
        if (m_dispObserverSecondary) {
            dispatcher->RegObserver(m_dispObserverSecondary.get());
        }
        if (m_dispObserver) {
            dispatcher->RegObserver(m_dispObserver.get());
        }

        if (m_mapVencObserver[vdGrp]) {
            dispatcher->RegObserver(m_mapVencObserver[vdGrp].get());
        }

        if (m_jpegEncoder) {
            dispatcher->RegJpegStage(m_jpegEncoder.get());
        }
    }

    DISPATCH_ATTR_T stAttr;
    stAttr.vdGrp = vdGrp;
    stAttr.strBmpFontPath = strFontPath;
    stAttr.nDepth = -1;
    stAttr.enDispType = AX_DISP_TYPE(nDispType);
    if (!dispatcher->Init(stAttr)) {
        return AX_FALSE;
    }

    m_mapDispatchObserver[vdGrp] = CObserverMaker::CreateObserver<CDispatchObserver>(dispatcher.get(), DISPVO_CHN);
    if (!m_mapDispatchObserver[vdGrp]) {
        LOG_M_E(TAG, "%s: create dispatch %d observer instance fail", __func__, vdGrp);
        return AX_FALSE;
    }

    m_mapDispatcher.emplace(vdGrp, std::move(dispatcher));

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::initOneDetector(AX_S32 vdGrp, const DETECT_CONFIG_T& detectConfig) {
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

    m_mapDetectObserver[vdGrp] = CObserverMaker::CreateObserver<CDetectObserver>(detect.get(), DETECT_CHN);
    if (!m_mapDetectObserver[vdGrp]) {
        LOG_M_E(TAG, "%s: create detect observer fail", __func__);
        return AX_FALSE;
    }

    m_mapDetect.emplace(vdGrp, std::move(detect));

    return AX_TRUE;
}

AX_BOOL CBoxBuilder::initOneDecoder(AX_S32 vdGrp, const STREAM_CONFIG_T& streamConfig) {
    const COMPRESS_CONFIG_T fbc = CBoxConfig::GetInstance()->GetCompressConfig();
    const DETECT_CONFIG_T &detCfg = CBoxConfig::GetInstance()->GetDetectConfig();

    const STREAMER_INFO_T &stInfo = m_mapStreamer[vdGrp]->GetStreamInfo();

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
        sprintf(name, "VDEC_GRP%d_DECODED_FPS", vdGrp);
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

    m_mapVDecoder[vdGrp] = make_unique<CVideoDecoder>();
    if (!m_mapVDecoder[vdGrp]) {
        LOG_M_E(TAG, "%s: create video decoder %d instance fail", __func__, vdGrp);
        return AX_FALSE;
    }

    if (!m_mapVDecoder[vdGrp]->Init(tGrpAttr)) {
        return AX_FALSE;
    }

    /* register vdec to streamer */
    m_mapStreamer[vdGrp]->RegObserver(m_mapVDecoder[vdGrp].get());

    if (!streamConfig.nLinkMode) {
        m_mapVDecoder[vdGrp]->RegisterObserver(DISPVO_CHN, m_mapDispatchObserver[vdGrp].get());
    }

    if (m_mapDetectObserver[vdGrp]) {
        m_mapVDecoder[vdGrp]->RegisterObserver(DETECT_CHN, m_mapDetectObserver[vdGrp].get());
    }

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
            m_mapVDecoder[vdGrp]->SetChnAttr(j, stChn.stAttr);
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
            sprintf((AX_CHAR *)stPoolConfig.PoolName, "vdec_%d_pp%d_pool", vdGrp, j);
            AX_POOL pool = CAXPoolManager::GetInstance()->CreatePool(stPoolConfig);
            if (AX_INVALID_POOLID == pool) {
                return AX_FALSE;
            }

            if (!m_mapVDecoder[vdGrp]->AttachPool((AX_VDEC_CHN)j, pool)) {
                return AX_FALSE;
            }

            LOG_M_C(TAG, "pool %2d (blkSize %d blkCount %d) is attached to VDEC vdGrp %d vdChn %d", pool, stPoolConfig.BlkSize,
                    stPoolConfig.BlkCnt, vdGrp, j);
        }
    }

    if (0 == streamConfig.nUserPool) {
        if (!CAXPoolManager::GetInstance()->CreateFloorPlan(512)) {
            return AX_FALSE;
        }
    }
    return AX_TRUE;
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