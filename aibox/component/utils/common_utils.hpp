#ifndef _AX650N_AIBOX_COMPONENT_UTILS_COMMONUTILS_H_
#define _AX650N_AIBOX_COMPONENT_UTILS_COMMONUTILS_H_

#include "ax_base_type.h"
#include "app_log_api.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <random>
#include <chrono>
#include <string.h>

#define UTILS "Utils"

class CommonUtils {
public:
    CommonUtils(AX_VOID) = default;
    ~CommonUtils(AX_VOID) = default;

    static std::string GetPPLConfigDir() {
        return "";
    }

    // static AX_BOOL LoadImage(const AX_CHAR* pszImge, AX_U64* pPhyAddr, AX_VOID** ppVirAddr, AX_U32 nImgSize) {
    //     if (nullptr == pszImge || 0 == nImgSize) {
    //         LOG_M_E(UTILS, "invailed param\n");
    //         return AX_FALSE;
    //     }

    //     FILE* fp = fopen(pszImge, "rb");
    //     if (fp) {
    //         fseek(fp, 0, SEEK_END);
    //         AX_U32 nFileSize = ftell(fp);
    //         if (nImgSize != nFileSize) {
    //             LOG_M_E(UTILS, "file size not right, %d != %d", nImgSize, nFileSize);
    //             fclose(fp);
    //             return AX_FALSE;
    //         }
    //         fseek(fp, 0, SEEK_SET);
    //         AX_S32 ret = AX_SYS_MemAlloc(pPhyAddr, ppVirAddr, nFileSize, 128, (AX_S8*)"LOAD_IMAGE");
    //         if (0 != ret) {
    //             LOG_M_E(UTILS, "AX_SYS_MemAlloc fail, ret=0x%x", ret);
    //             fclose(fp);
    //             return AX_FALSE;
    //         }
    //         if (fread(*ppVirAddr, 1, nFileSize, fp) != nFileSize) {
    //             LOG_M_E(UTILS, "fread fail, %s", strerror(errno));
    //             fclose(fp);
    //             return AX_FALSE;
    //         }

    //         fclose(fp);
    //         return AX_TRUE;
    //     } else {
    //         LOG_M_E(UTILS, "fopen %s fail, %s", pszImge, strerror(errno));
    //         return AX_FALSE;
    //     }
    // }

    static AX_BOOL GetIP(AX_CHAR* pOutIPAddress) {
        std::string strDevPrefix = "eth";
        for (char c = '0'; c <= '9'; ++c) {
            std::string strDevice = strDevPrefix + c;
            int fd;
            struct ifreq ifr;
            fd = socket(AF_INET, SOCK_DGRAM, 0);
            strcpy(ifr.ifr_name, strDevice.c_str());
            if (ioctl(fd, SIOCGIFADDR, &ifr) < 0) {
                ::close(fd);
                continue;
            }

            char* pIP = inet_ntoa(((struct sockaddr_in*)&(ifr.ifr_addr))->sin_addr);
            if (pIP) {
                strcpy((char*)pOutIPAddress, pIP);
                ::close(fd);
                return AX_TRUE;
            }
        }

        return AX_FALSE;
    }

    static std::string GetPathFromFileName(const std::string strFileName)
    {
        if (strFileName.empty()) {
            LOG_M_E(UTILS, "strFileName is empty");
            return "";
        }

        size_t pos = strFileName.find_last_of("/");
        std::string strPath = strFileName.substr(0, pos + 1);

        LOG_M_D(UTILS, "get file path: %s", strPath.c_str());

        return strPath;
    }

    static AX_U32 getRandomInt(AX_U32 nMin, AX_U32 nMax) {
        unsigned seed = std::chrono::system_clock::now().time_since_epoch().count();
        std::default_random_engine generator(seed);
        std::uniform_int_distribution<int> distribution(nMin, nMax);

        return distribution(generator);
    }
};

#endif // _AX650N_AIBOX_COMPONENT_UTILS_COMMONUTILS_H_
