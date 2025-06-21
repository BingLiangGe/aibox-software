#ifndef _AX650N_AIBOX_COMPONENT_UTILS_FRAMERATECTRLHELPER_H_
#define _AX650N_AIBOX_COMPONENT_UTILS_FRAMERATECTRLHELPER_H_

#include "ax_base_type.h"

class FramerateCtrlHelper {
public:
    FramerateCtrlHelper(AX_U32 nSrcFramerate, AX_U32 nDstFramerate);
    ~FramerateCtrlHelper(AX_VOID);

public:
    AX_BOOL FramerateCtrl(AX_BOOL bTry = AX_FALSE);

private:
    AX_U32 m_nSrcFramerate;
    AX_U32 m_nDstFramerate;
    AX_U64 m_nSeq;
};

#endif // _AX650N_AIBOX_COMPONENT_UTILS_FRAMERATECTRLHELPER_H_
