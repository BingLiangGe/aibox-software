#include "ax_stage.hpp"

using namespace std;

AX_VOID AXStage::StageThreadFunc(AX_VOID* pArg) {
    while (m_StageThread.IsRunning()) {
        CAXFrame* pFrame{nullptr};
        if (!m_qFrame.Pop(pFrame, -1)) {
            continue;
        }

        if (!pFrame) {
            continue;
        }

        if (ProcessFrame(pFrame)) {
            AXStage* pNextStage = GetNextStage();
            if (pNextStage) {
                if (pNextStage->EnqueueFrame(pFrame)) {
                    continue;
                }
            }
        }

        pFrame->FreeMem();
    }
}

AXStage::AXStage(const string& strName) : m_strStageName(strName) {
}

AXStage::~AXStage() {
    do {
        CAXFrame* pFrame{nullptr};
        if (!m_qFrame.Pop(pFrame, 0)) {
            break;
        }
        if (pFrame) {
            pFrame->FreeMem();
        }
    } while(1);
}

AX_BOOL AXStage::Init(AX_VOID) {
    return AX_TRUE;
}

AX_BOOL AXStage::DeInit(AX_VOID) {
    return AX_TRUE;
}

AX_BOOL AXStage::Start(AX_VOID) {
    if (m_StageThread.IsRunning()) {
        return AX_FALSE;
    }

    return AX_TRUE;
}

AX_BOOL AXStage::Start(STAGE_START_PARAM_PTR pStartParams) {
    if (m_StageThread.IsRunning()) {
        return AX_FALSE;
    }

    if (pStartParams && pStartParams->bStartProcessingThread) {
        if (!m_StageThread.Start([this](AX_VOID* pArg) -> AX_VOID { StageThreadFunc(pArg); }, nullptr, m_strStageName.c_str())) {
            return AX_FALSE;
        }
    }

    return AX_TRUE;
}

AX_BOOL AXStage::Stop(AX_VOID) {
    m_StageThread.Stop();
    m_qFrame.Wakeup();
    m_StageThread.Join();

    return AX_TRUE;
}

AX_BOOL AXStage::EnqueueFrame(CAXFrame* pFrame) {
    if (!m_StageThread.IsRunning() ||
        !m_qFrame.Push(pFrame)) {
        pFrame->FreeMem();
        return AX_FALSE;
    }
    return AX_TRUE;
}

AX_BOOL AXStage::ProcessFrame(CAXFrame* pFrame) {
    return AX_TRUE;
}

AXStage* AXStage::BindNextStage(AXStage* pNext) {
    if (!pNext) {
        return nullptr;
    }

    m_pNextStage = pNext;
    return pNext;
}

AXStage* AXStage::GetNextStage(AX_VOID) {
    return m_pNextStage;
}

const string& AXStage::GetStageName(AX_VOID) const {
    return m_strStageName;
}

AX_VOID AXStage::SetCapacity(AX_S32 nCapacity) {
    m_qFrame.SetCapacity(nCapacity);
}