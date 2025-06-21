#ifndef _AX650N_AIBOX_COMPONENT_CONFIG_INIWRAPPER_H_
#define _AX650N_AIBOX_COMPONENT_CONFIG_INIWRAPPER_H_

#include "ax_base_type.h"
#include "ini_file.h"
#include <string>
#include <map>

class IniWrapper final {
public:
    IniWrapper(AX_VOID) = default;
    ~IniWrapper(AX_VOID) = default;

    AX_BOOL Load(const std::string& strIniPath);
    AX_S32 GetIntValue(const std::string& strAppName, const std::string& strKeyName, AX_S32 nDefault);
    AX_BOOL SetIntValue(const std::string& strAppName, const std::string& strKeyName, AX_S32 nValue);
    AX_F64 GetDoubleValue(const std::string& strAppName, const std::string& strKeyName, AX_F64 dDefault);
    std::string GetStringValue(const std::string& strAppName, const std::string& strKeyName, const std::string& strDefault);

    /* get all key=value of specified section */
    AX_VOID GetAllKeys(const std::string& strAppName, std::map<std::string, std::string> &mapKeys);

    AX_VOID GetIntValue(const std::string& strAppName, const std::string& strKeyName, vector<AX_S32> &values);
    AX_VOID GetDoubleValue(const std::string& strAppName, const std::string& strKeyName, vector<AX_F64> &values);

private:
    AX_VOID Str2Array(const std::string &strValues, vector<AX_F64> &szOut);

private:
    inifile::IniFile m_ini;
};

#endif // _AX650N_AIBOX_COMPONENT_CONFIG_INIWRAPPER_H_
