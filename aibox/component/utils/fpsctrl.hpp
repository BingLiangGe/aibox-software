#ifndef _AX650N_AIBOX_COMPONENT_UTILS_FPSCTRL_H_
#define _AX650N_AIBOX_COMPONENT_UTILS_FPSCTRL_H_

#include "ax_base_type.h"

class FpsCtrl {
public:
    FpsCtrl(AX_U32 nFps);

    AX_VOID Reset(AX_VOID);
    AX_VOID Control(AX_U64 nSeqNum, AX_U32 nMargin = 0 /* microseconds */);
    AX_U64 GetCurPTS(AX_VOID);

private:
    /* microseconds */
    AX_S32 m_nIntervl = {0};
    AX_U64 m_nNextPTS = {0};
    AX_U64 m_nCurrPTS = {0};
};

inline AX_VOID FpsCtrl::Reset(AX_VOID) {
    m_nCurrPTS = 0;
    m_nNextPTS = 0;
}

inline AX_U64 FpsCtrl::GetCurPTS(AX_VOID) {
    return m_nCurrPTS;
}

#endif // _AX650N_AIBOX_COMPONENT_UTILS_FPSCTRL_H_
