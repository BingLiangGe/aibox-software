#ifndef _AX650N_AIBOX_COMPONENT_DETECT_DETECTOBSERVER_H_
#define _AX650N_AIBOX_COMPONENT_DETECT_DETECTOBSERVER_H_

#include "AXFrame.hpp"
#include "detector.hpp"
#include "IObserver.h"

#include <exception>

/**
 * @brief
 *
 */
class DetectObserver final : public IObserver {
public:
    DetectObserver(Detector* pSink, AX_U32 nChn) noexcept : m_pSink(pSink){};
    virtual ~DetectObserver(AX_VOID) = default;

    AX_BOOL OnRecvData(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, AX_VOID* pData) override {
        if (nullptr == pData) {
            return AX_FALSE;
        }

        if (E_OBS_TARGET_TYPE_VDEC == eTarget) {
            CAXFrame* pFrame = (CAXFrame*)pData;
            return m_pSink->SendFrame(*pFrame);
        } else if (E_OBS_TARGET_TYPE_IVPS == eTarget) {
            CAXFrame* pFrame = (CAXFrame*)pData;
            return m_pSink->SendFrame(*pFrame);
        }

        return AX_FALSE;
    }

    AX_BOOL OnRegisterObserver(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, OBS_TRANS_ATTR_PTR pParams) override {
        return AX_TRUE;
    }

private:
    Detector* m_pSink;
};

#endif // _AX650N_AIBOX_COMPONENT_DETECT_DETECTOBSERVER_H_
