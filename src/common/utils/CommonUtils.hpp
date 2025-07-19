/**************************************************************************************************
 *
 * Copyright (c) 2019-2024 Axera Semiconductor Co., Ltd. All Rights Reserved.
 *
 * This source file is the property of Axera Semiconductor Co., Ltd. and
 * may not be copied or distributed in any isomorphic form without the prior
 * written consent of Axera Semiconductor Co., Ltd.
 *
 **************************************************************************************************/

#pragma once

#include <arpa/inet.h>
#include <dirent.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <random>
#include <chrono>
#include "ax_base_type.h"

#define UTILS "Utils"

class CCommonUtils {
public:
    CCommonUtils(AX_VOID) = default;
    ~CCommonUtils(AX_VOID) = default;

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
            LOG_MM_E(UTILS, "strFileName is empty");
            return "";
        }

        size_t pos = strFileName.find_last_of("/");
        std::string strPath = strFileName.substr(0, pos + 1);

        LOG_MM_D(UTILS, "get file path: %s", strPath.c_str());

        return strPath;
    }

    static AX_U32 getRandomInt(AX_U32 nMin, AX_U32 nMax) {
        unsigned seed = std::chrono::system_clock::now().time_since_epoch().count();
        std::default_random_engine generator(seed);
        std::uniform_int_distribution<int> distribution(nMin, nMax);

        return distribution(generator);
    }
};
