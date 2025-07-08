#ifndef _AX650N_AIBOX_COMPONENT_DISPATCH_DISPATCHOBSERVER_H_
#define _AX650N_AIBOX_COMPONENT_DISPATCH_DISPATCHOBSERVER_H_

#include <list>

#include "AXFrame.hpp"
#include "AXLockQ.hpp"
#include "AXThread.hpp"
#include "bmp_osd.hpp"
#include "detect_result.hpp"
#include "IObserver.h"

#define DRAW_FHVP_LABEL
/**
 * @brief
 *
 */
typedef struct {
    AX_S32 vdGrp;
    std::string strBmpFontPath;
    AX_S32 nDepth;
} DISPATCH_ATTR_T;

class Dispatcher {
public:
    Dispatcher(AX_VOID) = default;

    AX_BOOL Init(const DISPATCH_ATTR_T& stAttr);
    AX_BOOL DeInit(AX_VOID);

    AX_BOOL Start(AX_VOID);
    AX_BOOL Stop(AX_VOID);
    AX_BOOL Clear(AX_VOID);

    AX_BOOL SendFrame(const CAXFrame& axFrame);

    AX_BOOL RegObserver(IObserver* pObs);
    AX_BOOL UnRegObserver(IObserver* pObs);

    AX_VOID EnableSwitching(AX_BOOL bEnable = AX_TRUE) { m_bAlgoSwitching = bEnable; };

    AX_S32  GetGrp() { return m_vdGrp; };

protected:
    AX_VOID DispatchThread(AX_VOID* pArg);
    AX_VOID ClearQueue(AX_VOID);
    AX_VOID DrawBox(const CAXFrame& axFrame, const DETECT_RESULT_T& fhvp);

private:
    AX_VOID GenSimulateResult(DETECT_RESULT_T& tResult);

protected:
    CAXLockQ<CAXFrame> m_qFrame;
    CAXThread m_DispatchThread;
    std::list<IObserver*> m_lstObs;
    AX_S32 m_vdGrp{0};
    AX_BOOL m_bAlgoSwitching {AX_FALSE};

#ifdef DRAW_FHVP_LABEL
    BmpOSD m_font;
#endif
};

#endif // _AX650N_AIBOX_COMPONENT_DISPATCH_DISPATCHOBSERVER_H_
