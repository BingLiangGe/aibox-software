#include "CommonUtils.hpp"

#include "AppLogApi.h"

// 实现部分
AX_BOOL CCommonUtils::GetIP(AX_CHAR* pOutIPAddress) {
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

std::string CCommonUtils::GetMacAddress(const std::string& interface) {
    int sockfd;
    struct ifreq ifr;

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) return "";

    memset(&ifr, 0, sizeof(struct ifreq));
    strncpy(ifr.ifr_name, interface.c_str(), IFNAMSIZ - 1);

    if (ioctl(sockfd, SIOCGIFHWADDR, &ifr) < 0) {
        close(sockfd);
        return "";
    }

    std::string mac = macAddressToString(ifr.ifr_hwaddr.sa_data);
    close(sockfd);

    return mac;
}

bool CCommonUtils::SetStaticIP(const std::string& interface, 
                             const std::string& ip, 
                             const std::string& netmask,
                             const std::string& gateway,
                             const std::vector<std::string>& dns_servers) {
    std::stringstream yaml;

    printf("Setting static IP for interface: %s, IP: %s, Netmask: %s, Gateway: %s\n", 
           interface.c_str(), ip.c_str(), netmask.c_str(), gateway.c_str());
    
    yaml << "network:\n"
         << "  version: 2\n"
         << "  renderer: NetworkManager\n"
         << "  ethernets:\n"
         << "    " << interface << ":\n"
         << "      dhcp4: false\n"
         << "      addresses: [" << ip << "/" << netmask << "]\n"
         << "      routes:\n"
         << "        - to: default\n"
         << "          via: " << gateway << "\n";
    
    if (!dns_servers.empty()) {
        yaml << "      nameservers:\n"
             << "        addresses: [";
        for (size_t i = 0; i < dns_servers.size(); ++i) {
            yaml << dns_servers[i];
            if (i != dns_servers.size() - 1) yaml << ", ";
        }
        yaml << "]\n";
    }

    if (!writeToFile(yaml.str())) {
        return false;
    }
    
    return applyNetplan();
}

bool CCommonUtils::EnableDHCP(const std::string& interface) {
    std::stringstream yaml;
    
    yaml << "network:\n"
         << "  version: 2\n"
         << "  renderer: NetworkManager\n"
         << "  ethernets:\n"
         << "    " << interface << ":\n"
         << "      dhcp4: true\n";
    
    if (!writeToFile(yaml.str())) {
        return false;
    }
    
    return applyNetplan();
}

std::vector<NetworkConfig> CCommonUtils::GetNetworkInfo() {
    std::vector<NetworkConfig> configs;
    auto interfaces = executeCommand("ip -o link show | awk -F': ' '{print $2}'");
    
    for (const auto& iface : interfaces) {
        std::string name = iface.substr(0, iface.find_first_of("\n"));
        NetworkConfig config;
        config.name = name;
        config.isDHCP = true;
        
        auto ipInfo = executeCommand("ip -o -4 addr show " + name);
        if (!ipInfo.empty()) {
            std::regex ipRegex(R"((\d+\.\d+\.\d+\.\d+)/(\d+))");
            std::smatch match;
            if (std::regex_search(ipInfo[0], match, ipRegex)) {
                config.ip = match.str(1);
                config.netmask = cidrToNetmask(match.str(2));
                config.isDHCP = false;
            }
        }
        
        auto routeInfo = executeCommand("ip route show dev " + name);
        for (const auto& line : routeInfo) {
            if (line.find("default via") != std::string::npos) {
                std::regex gwRegex(R"(via (\d+\.\d+\.\d+\.\d+))");
                std::smatch match;
                if (std::regex_search(line, match, gwRegex)) {
                    config.gateway = match.str(1);
                }
            }
        }
        
        auto resolv = executeCommand("cat /etc/resolv.conf");
        for (const auto& line : resolv) {
            if (line.find("nameserver") != std::string::npos) {
                std::regex dnsRegex(R"((\d+\.\d+\.\d+\.\d+))");
                std::smatch match;
                if (std::regex_search(line, match, dnsRegex)) {
                    config.dns.push_back(match.str(1));
                }
            }
        }
        
        configs.push_back(config);
    }
    
    return configs;
}

std::string CCommonUtils::GetPathFromFileName(const std::string& strFileName) {
    if (strFileName.empty()) {
        LOG_MM_E(UTILS, "strFileName is empty");
        return "";
    }

    size_t pos = strFileName.find_last_of("/");
    return strFileName.substr(0, pos + 1);
}

// 私有方法实现
std::vector<std::string> CCommonUtils::executeCommand(const std::string& cmd) {
    std::vector<std::string> output;
    char buffer[128];
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return output;
    
    while (fgets(buffer, sizeof(buffer), pipe)) {
        output.push_back(buffer);
    }
    pclose(pipe);
    return output;
}

std::string CCommonUtils::extractCIDR(const std::string& ipWithCIDR) {
    size_t pos = ipWithCIDR.find('/');
    return (pos != std::string::npos) ? ipWithCIDR.substr(pos + 1) : "";
}

std::string CCommonUtils::cidrToNetmask(const std::string& cidr) {
    int mask = std::stoi(cidr);
    uint32_t netmask = 0xFFFFFFFF << (32 - mask);
    return std::to_string((netmask >> 24) & 0xFF) + "." +
           std::to_string((netmask >> 16) & 0xFF) + "." +
           std::to_string((netmask >> 8) & 0xFF) + "." +
           std::to_string(netmask & 0xFF);
}

bool CCommonUtils::isYamlFile(const std::string& filename) {
    size_t dot_pos = filename.find_last_of(".");
    return dot_pos != std::string::npos && 
           filename.substr(dot_pos) == ".yaml";
}

std::vector<std::string> CCommonUtils::listDirectory(const std::string& path) {
    std::vector<std::string> files;
    DIR* dir = opendir(path.c_str());
    if (!dir) return files;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_type == DT_REG) { // 只处理普通文件
            files.push_back(entry->d_name);
        }
    }
    closedir(dir);
    return files;
}

std::string CCommonUtils::macAddressToString(const char* mac) {
    std::ostringstream macStr;
    macStr << std::hex << std::setw(2) << std::setfill('0')
        << (int)mac[0] << ":"
        << (int)mac[1] << ":"
        << (int)mac[2] << ":"
        << (int)mac[3] << ":"
        << (int)mac[4] << ":"
        << (int)mac[5];
    return macStr.str();
}

bool CCommonUtils::writeToFile(const std::string& content) {
    std::ofstream file(NETPLAN_FILE, std::ios::trunc);
    if (!file.is_open()) {
        std::cerr << "Error: Cannot open file " << NETPLAN_FILE << std::endl;
        return false;
    }
    file << content;
    return true;
}

bool CCommonUtils::applyNetplan() {
    return std::system("sudo netplan apply") == 0;
}
