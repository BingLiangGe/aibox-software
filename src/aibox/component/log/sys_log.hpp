#ifndef _AX650N_AIBOX_COMPONENT_LOG_SYSLOG_H_
#define _AX650N_AIBOX_COMPONENT_LOG_SYSLOG_H_

#include "iapp_log.hpp"

#ifndef __X86__
#include <ax_sys_log.h>
#endif
#include <stdio.h>
#include <string.h>

class StdLog : public IAppLog {
public:
    StdLog(AX_VOID) = default;
    virtual ~StdLog(AX_VOID) = default;

    AX_BOOL Open(const APP_LOG_ATTR_T &stAttr) override {
        return AX_TRUE;
    };

    AX_VOID Log(AX_S32 nLv, const AX_CHAR *pStr) override {
        fprintf(stdout, "%s", pStr);
    };

    AX_VOID Close(AX_VOID) override{};
};

class SysLog : public IAppLog {
public:
    SysLog(AX_VOID) = default;
    virtual ~SysLog(AX_VOID) = default;

    AX_BOOL Open(const APP_LOG_ATTR_T &stAttr) override {
        strcpy(m_szAppName, stAttr.szAppName);
        return AX_TRUE;
    };

    AX_VOID Log(AX_S32 nLv, const AX_CHAR *pStr) override {
#ifndef __X86__
        if (m_bSysModuleInited) {
            AX_SYS_LogPrint_Ex(nLv, m_szAppName, AX_ID_USER, "%s", pStr);
        } else {
            fprintf(stdout, "%s", pStr);
        }
#endif
    };

    AX_VOID Close(AX_VOID) override{};

    AX_VOID SetSysModuleInited(AX_BOOL bInited) {
        m_bSysModuleInited = bInited;
    };

private:
    AX_CHAR m_szAppName[MAX_APP_NAME_LEN]{"APP"};
    AX_BOOL m_bSysModuleInited{AX_FALSE};
};

#endif // _AX650N_AIBOX_COMPONENT_LOG_SYSLOG_H_
