#ifndef _AX650N_AIBOX_COMPONENT_LOG_IAPPLOG_H_
#define _AX650N_AIBOX_COMPONENT_LOG_IAPPLOG_H_

#include "app_log_api.h"

class IAppLog {
public:
    virtual ~IAppLog(AX_VOID) = default;

    virtual AX_BOOL Open(const APP_LOG_ATTR_T &stAttr) = 0;
    virtual AX_VOID Log(AX_S32 nLv, const AX_CHAR *pStr) = 0;
    virtual AX_VOID Close(AX_VOID) = 0;
};

#endif // _AX650N_AIBOX_COMPONENT_LOG_IAPPLOG_H_