#ifndef _AX650N_AIBOX_COMPONENT_VO_VOOBSERVERT_H_
#define _AX650N_AIBOX_COMPONENT_VO_VOOBSERVERT_H_

#include <exception>
#include "AXFrame.hpp"
#include "IObserver.h"
#include "video_output.hpp"

#include "axcl_rt_memory.h"

/**
 * @brief
 *
 */
class VoObserver final : public IObserver {
public:
    VoObserver(VideoOutput* pSink, AX_U32 nChn) noexcept : m_pSink(pSink), m_nChn(nChn){};
    virtual ~VoObserver(AX_VOID) = default;

    AX_BOOL OnRecvData(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, AX_VOID* pData) override {
        if (nullptr == pData) {
            return AX_FALSE;
        }

        CAXFrame fAxFrame = *(CAXFrame *)pData;

        // fAxFrame.stFrame.stVFrame.stVFrame.u32FrameFlag |= AX_FRM_FLG_FR_CTRL;

        m_pSink->SendFrame(m_pSink->GetVideoChn(nGrp), fAxFrame, -1);

        return AX_FALSE;
    }

    AX_BOOL OnRegisterObserver(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, OBS_TRANS_ATTR_PTR pParams) override {
        return AX_TRUE;
    }

private:
    VideoOutput* m_pSink;
    AX_U32 m_nChn;
};

#endif // _AX650N_AIBOX_COMPONENT_VO_VOOBSERVERT_H_
