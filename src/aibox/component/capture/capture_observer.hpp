#ifndef _AX650N_AIBOX_COMPONENT_CAPTURE_CAPTUREOBSERVER_H_
#define _AX650N_AIBOX_COMPONENT_CAPTURE_CAPTUREOBSERVER_H_

#include "capture.hpp"
#include "IObserver.h"

#define MAX_CAP_GRP (32)

class CAXFrame;


class CaptureObserver : public IObserver {
public:
    CaptureObserver(Capture* pSink) : m_pSink(pSink) {
        m_nSkipFrm = m_pSink->GetSkipFrm();
        memset(m_nSeqNum, 0x0, sizeof(m_nSeqNum));
    };
    ~CaptureObserver(AX_VOID) = default;

public:
    AX_BOOL OnRecvData(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, AX_VOID* pData) override {
        CAXFrame* paxFrame = static_cast<CAXFrame*>(pData);
        if (SkipFrame(nGrp, paxFrame)) {
            return AX_TRUE;
        }
        else {
            return m_pSink->SendFrame(nGrp, paxFrame);
        }
    }

    AX_BOOL OnRegisterObserver(OBS_TARGET_TYPE_E eTarget, AX_U32 nGrp, AX_U32 nChn, OBS_TRANS_ATTR_PTR pParams) override {
        return AX_TRUE;
    }

protected:
    AX_BOOL SkipFrame(AX_U32 nGrp, CAXFrame* paxFrame) {
        return (0 == (++m_nSeqNum[nGrp] % m_nSkipFrm)) ? AX_FALSE : AX_TRUE;
    }

private:
    Capture* m_pSink{nullptr};
    AX_U64 m_nSeqNum[MAX_CAP_GRP];
    AX_U32 m_nSkipFrm{0};
};

#endif // _AX650N_AIBOX_COMPONENT_CAPTURE_CAPTUREOBSERVER_H_
