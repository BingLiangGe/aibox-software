/**************************************************************************************************
 *
 * Copyright (c) 2019-2024 Axera Semiconductor Co., Ltd. All Rights Reserved.
 *
 * This source file is the property of Axera Semiconductor Co., Ltd. and
 * may not be copied or distributed in any isomorphic form without the prior
 * written consent of Axera Semiconductor Co., Ltd.
 *
 **************************************************************************************************/

#pragma once
#include "AXRtspServer.h"
#include "IObserver.h"

#include "loong_rtc_sdk.h"
#include "task_manager.hpp"

#define RTSP_OBS "RTSP_OBS"

class CAXRtspObserver : public IObserver {
public:
    CAXRtspObserver(CAXRtspServer* pSink) : m_pSink(pSink){};
    virtual ~CAXRtspObserver(AX_VOID) = default;
public:
    AX_BOOL IsSame(AX_U32 nGrp, AX_U32 nChn) const {
        return (m_nGroup == nGrp && m_nChannel == nChn) ? AX_TRUE : AX_FALSE;
    }

    AX_VOID UpdateVideoPayloadType(AX_BOOL bEnable, AX_PAYLOAD_TYPE_E ePayloadType) {
        m_stSessAttr.stVideoAttr.bEnable = bEnable;
        m_stSessAttr.stVideoAttr.ePt = ePayloadType;
        m_pSink->UpdateSessionAttr(m_nChannel, m_stSessAttr);
    }

public:
    AX_BOOL OnRecvData(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, AX_VOID* pData) override {
        if (!m_pSink) {
            return AX_TRUE;
        }

        if (E_OBS_TARGET_TYPE_VENC == eTarget) {
            if (nChn >= MAX_RTSP_CHANNEL_NUM || nullptr == pData) {
                LOG_M_E(RTSP_OBS, "Invalid NALU data(chn=%d, pData=0x%08X).", nChn, pData);
                return AX_FALSE;
            }

            AX_VENC_PACK_T* pVencPack = &((AX_VENC_STREAM_T*)pData)->stPack;

            if (PT_H264 == pVencPack->enType ||  PT_H265 == pVencPack->enType) {
                if (nullptr == pVencPack->pu8Addr || 0 == pVencPack->u32Len) {
                    LOG_M_E(RTSP_OBS, "Invalid NALU data(chn=%d, buff=0x%08X, len=%d).", nChn, pVencPack->pu8Addr, pVencPack->u32Len);
                    return AX_FALSE;
                }

                if (PT_H264 == pVencPack->enType) {
                    auto task_id = CTaskManager::GetInstance()->GetTaskIDFromeChannelID(m_nChannel);
                    if (!task_id.empty()) {
                        // If PTS is 0, set it to a default value for testing
                        if (pVencPack->u64PTS == 0) {
                            static AX_U64 s_nLastPts = 0;
                            pVencPack->u64PTS = s_nLastPts; // 15fps
                            s_nLastPts = s_nLastPts + 66 * (10LL * 1000LL); // 15fps
                        }
                        SdkFrame frame;
                        frame.size = pVencPack->u32Len;
                        frame.frameData = pVencPack->pu8Addr;
                        frame.presentationTs = pVencPack->u64PTS;
                        SdkWriteVideoFrame(task_id.c_str(), &frame);
                    }
                }

                AX_BOOL bIFrame = (AX_VENC_INTRA_FRAME == pVencPack->enCodingType) ? AX_TRUE : AX_FALSE;
                return m_pSink->SendNalu(m_nChannel, pVencPack->pu8Addr, pVencPack->u32Len, pVencPack->u64PTS, bIFrame);
            }
        }

        return AX_FALSE;
    }

    AX_BOOL OnRegisterObserver(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, OBS_TRANS_ATTR_PTR pParams) override {
        if (nullptr == pParams || (E_OBS_TARGET_TYPE_VENC != eTarget && E_OBS_TARGET_TYPE_AENC != eTarget)) {
            return AX_FALSE;
        }

        if (E_OBS_TARGET_TYPE_VENC == eTarget) {
            m_nGroup = nGrp;
            m_nChannel = nChn;

            m_stSessAttr.nChannel = nChn;
            m_stSessAttr.stVideoAttr.bEnable = AX_TRUE;
            m_stSessAttr.stVideoAttr.ePt = (AX_PAYLOAD_TYPE_E)pParams->nPayloadType;
            m_stSessAttr.stVideoAttr.nMaxFrmSize = 700000;
            m_stSessAttr.stVideoAttr.nBitRate = (AX_U32)pParams->nBitRate;

            return m_pSink->AddSessionAttr(pParams->nChannel, m_stSessAttr);
        }

        return AX_TRUE;
    }

private:
    CAXRtspServer* m_pSink{nullptr};
    AX_U32 m_nGroup{0};
    AX_U32 m_nChannel{0};
    RTSP_SESS_ATTR_T m_stSessAttr;
};
