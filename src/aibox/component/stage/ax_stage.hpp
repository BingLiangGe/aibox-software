#ifndef _AX650N_AIBOX_COMPONENT_STAGE_AXSTAGE_H_
#define _AX650N_AIBOX_COMPONENT_STAGE_AXSTAGE_H_

#include "AXFrame.hpp"
#include "AXLockQ.hpp"
#include "AXThread.hpp"
#include "IModule.h"

#include <string>

typedef struct _STAGE_START_PARAMS {
    /* Indicates whether Stage would start frame processing thread, usually enabled on non-link channels */
    AX_BOOL bStartProcessingThread;
} STAGE_START_PARAM_T, *STAGE_START_PARAM_PTR;

/**
 * @brief
 *
 */
class AXStage : public IModule {
public:
    AXStage(const std::string& strName);
    virtual ~AXStage(AX_VOID);

    const std::string& GetStageName(AX_VOID) const;
    AX_VOID SetCapacity(AX_S32 nCapacity);

    AXStage* BindNextStage(AXStage* pNext);
    AXStage* GetNextStage(AX_VOID);

    virtual AX_BOOL Init(AX_VOID) override;
    virtual AX_BOOL DeInit(AX_VOID) override;

    virtual AX_BOOL Start(AX_VOID) override;
    virtual AX_BOOL Stop(AX_VOID) override;
    virtual AX_BOOL Start(STAGE_START_PARAM_PTR pStartParams);

    virtual AX_BOOL EnqueueFrame(CAXFrame* pFrame);

protected:
    virtual AX_BOOL ProcessFrame(CAXFrame* pFrame);
    virtual AX_VOID StageThreadFunc(AX_VOID* pArg);

protected:
    CAXLockQ<CAXFrame*> m_qFrame;
    std::string m_strStageName;
    AXStage* m_pNextStage{nullptr};
    CAXThread m_StageThread;
};

#endif // _AX650N_AIBOX_COMPONENT_STAGE_AXSTAGE_H_
