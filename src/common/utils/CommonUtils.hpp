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
#include <sstream>
#include <iomanip>
#include <string>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <cstdlib>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <linux/netlink.h>
#include <regex>
#include "ax_base_type.h"

#define UTILS "Utils"

struct NetworkConfig {
    std::string name;
    bool isDHCP;
    std::string ip;
    std::string netmask;
    std::string gateway;
    std::vector<std::string> dns;
};

class CCommonUtils {
public:
    CCommonUtils() = default;
    ~CCommonUtils() = default;

    // 网络相关公共接口
    static AX_BOOL GetIP(AX_CHAR* pOutIPAddress);
    static std::string GetMacAddress(const std::string& interface);
    static bool SetStaticIP(const std::string& interface, 
                          const std::string& ip, 
                          const std::string& netmask,
                          const std::string& gateway,
                          const std::vector<std::string>& dns_servers);
    static bool EnableDHCP(const std::string& interface);
    static std::vector<NetworkConfig> GetNetworkInfo();

    // 文件路径相关
    static std::string GetPathFromFileName(const std::string& strFileName);

private:
    // 网络配置私有方法
    static std::vector<std::string> executeCommand(const std::string& cmd);
    static std::string extractCIDR(const std::string& ipWithCIDR);
    static std::string cidrToNetmask(const std::string& cidr);
    static std::string macAddressToString(const char* mac);
    static bool writeToFile(const std::string& content);
    static bool applyNetplan();
    static bool isYamlFile(const std::string& filename);
    static std::vector<std::string> listDirectory(const std::string& path);

    // 常量
    static constexpr const char* NETPLAN_FILE = "/etc/netplan/01-network-manager-all.yaml";
    static constexpr const char* NETPLAN_DIR = "/etc/netplan/";
};
