#ifndef _AX650N_AIBOX_COMPONENT_LOG_APPLOGWRAPPER_H_
#define _AX650N_AIBOX_COMPONENT_LOG_APPLOGWRAPPER_H_

#include "app_log.hpp"
#include "sys_log.hpp"

class AppLogWrapper {
public:
    AppLogWrapper(AX_VOID) = default;
    virtual ~AppLogWrapper(AX_VOID) = default;

    virtual AX_S32 Init(const APP_LOG_ATTR_T *pstAttr);
    virtual AX_VOID DeInit(AX_VOID);

    AX_S32 GetLogLevel(AX_VOID) const {
        return m_stAttr.nLv;
    };

    AX_VOID SetLogLevel(AX_S32 nLv) {
        if (nLv >= APP_LOG_CRITICAL && nLv < APP_LOG_BUTT) {
            m_stAttr.nLv = nLv;
        }
    };

    AX_VOID SetSysModuleInited(AX_BOOL bInited) {
        if (m_pSysLog) {
            m_pSysLog->SetSysModuleInited(bInited);
        }
    };

    virtual AX_VOID LogArgStr(AX_S32 nLv, const AX_CHAR *pFmt, va_list va);
    virtual AX_VOID LogFmtStr(AX_S32 nLv, const AX_CHAR *pFmt, ...);
    virtual AX_VOID LogBufData(AX_S32 nLv, const AX_VOID *pBuf, AX_U32 nBufSize, AX_U32 nFlag);

protected:
    AX_VOID Logging(AX_S32 nLv, const AX_CHAR *pStr) {
        if (m_pSysLog) {
            m_pSysLog->Log(nLv, pStr);
        }

        if (m_pStdLog) {
            m_pStdLog->Log(nLv, pStr);
        }

        if (m_pAppLog) {
            m_pAppLog->Log(nLv, pStr);
        }
    };

    AX_U64 GetTickCount(AX_VOID);

protected:
    APP_LOG_ATTR_T m_stAttr;
    SysLog *m_pSysLog{nullptr};
    StdLog *m_pStdLog{nullptr};
    AppLog *m_pAppLog{nullptr};
};

#endif // _AX650N_AIBOX_COMPONENT_LOG_APPLOGWRAPPER_H_
