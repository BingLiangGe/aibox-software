#ifndef _AX650N_AIBOX_COMPONENT_LOG_APPLOG_H_
#define _AX650N_AIBOX_COMPONENT_LOG_APPLOG_H_

#include "iapp_log.hpp"

#include <stdio.h>
#include <mutex>
#include <string>

#define MAX_APP_LOG_FILE_COUNT (5)

class AppLog : public IAppLog {
public:
    AppLog(AX_VOID) = default;
    virtual ~AppLog(AX_VOID) = default;

    AX_BOOL Open(const APP_LOG_ATTR_T &stAttr) override;
    AX_VOID Log(AX_S32 nLv, const AX_CHAR *pStr) override;
    AX_VOID Close(AX_VOID) override;

protected:
    AX_BOOL SwitchFile(AX_VOID);

private:
    FILE *m_fp{nullptr};
    std::string m_arrFiles[MAX_APP_LOG_FILE_COUNT];
    std::mutex m_mtx;
};

#endif // _AX650N_AIBOX_COMPONENT_LOG_APPLOG_H_
