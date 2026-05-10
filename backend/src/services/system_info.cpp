#include "services/system_info.h"
#include "common/exceptions.h"
#include <algorithm>
#include <thread>
#include <chrono>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#include <iphlpapi.h>
#include <pdh.h>
#include <tlhelp32.h>
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "psapi.lib")
#else
#include <sys/sysinfo.h>
#include <sys/statvfs.h>
#include <dirent.h>
#include <unistd.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#endif

namespace sysmon {

#ifdef _WIN32
// Windows implementations

CpuInfo SystemInfo::getCpuInfo() {
    CpuInfo info;
    
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    info.cores = sysInfo.dwNumberOfProcessors;
    info.threads = sysInfo.dwNumberOfProcessors;
    
    // Get CPU model from registry
    HKEY hKey;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, 
        "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 
        0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        char buffer[256];
        DWORD bufferSize = sizeof(buffer);
        if (RegQueryValueExA(hKey, "ProcessorNameString", NULL, NULL, 
            (LPBYTE)buffer, &bufferSize) == ERROR_SUCCESS) {
            info.model = buffer;
        }
        DWORD mhz;
        bufferSize = sizeof(mhz);
        if (RegQueryValueExA(hKey, "~MHz", NULL, NULL, 
            (LPBYTE)&mhz, &bufferSize) == ERROR_SUCCESS) {
            info.frequency_mhz = static_cast<double>(mhz);
        }
        RegCloseKey(hKey);
    }
    
    info.usage_percent = calculateCpuUsage();
    return info;
}

double SystemInfo::calculateCpuUsage() {
    static ULARGE_INTEGER lastIdleTime = {0}, lastKernelTime = {0}, lastUserTime = {0};
    
    FILETIME idleTime, kernelTime, userTime;
    if (!GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        return 0.0;
    }
    
    ULARGE_INTEGER idle, kernel, user;
    idle.LowPart = idleTime.dwLowDateTime;
    idle.HighPart = idleTime.dwHighDateTime;
    kernel.LowPart = kernelTime.dwLowDateTime;
    kernel.HighPart = kernelTime.dwHighDateTime;
    user.LowPart = userTime.dwLowDateTime;
    user.HighPart = userTime.dwHighDateTime;
    
    if (lastIdleTime.QuadPart == 0) {
        lastIdleTime = idle;
        lastKernelTime = kernel;
        lastUserTime = user;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return calculateCpuUsage();
    }
    
    ULONGLONG idleDiff = idle.QuadPart - lastIdleTime.QuadPart;
    ULONGLONG kernelDiff = kernel.QuadPart - lastKernelTime.QuadPart;
    ULONGLONG userDiff = user.QuadPart - lastUserTime.QuadPart;
    ULONGLONG totalDiff = kernelDiff + userDiff;
    
    lastIdleTime = idle;
    lastKernelTime = kernel;
    lastUserTime = user;
    
    if (totalDiff == 0) return 0.0;
    return (1.0 - static_cast<double>(idleDiff) / totalDiff) * 100.0;
}

MemoryInfo SystemInfo::getMemoryInfo() {
    MemoryInfo info;
    
    MEMORYSTATUSEX memStatus;
    memStatus.dwLength = sizeof(memStatus);
    if (!GlobalMemoryStatusEx(&memStatus)) {
        throw SystemException("Failed to get memory info");
    }
    
    info.total_bytes = memStatus.ullTotalPhys;
    info.available_bytes = memStatus.ullAvailPhys;
    info.used_bytes = info.total_bytes - info.available_bytes;
    info.usage_percent = static_cast<double>(info.used_bytes) / info.total_bytes * 100.0;
    
    return info;
}

std::vector<ProcessInfo> SystemInfo::getProcessList(int limit, const std::string& sort_by) {
    std::vector<ProcessInfo> processes;
    
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        throw SystemException("Failed to create process snapshot");
    }
    
    PROCESSENTRY32 pe32;
    pe32.dwSize = sizeof(pe32);
    
    if (Process32First(snapshot, &pe32)) {
        do {
            ProcessInfo proc;
            proc.pid = pe32.th32ProcessID;
            proc.name = pe32.szExeFile;
            proc.status = "running";
            
            HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, 
                                          FALSE, pe32.th32ProcessID);
            if (hProcess) {
                PROCESS_MEMORY_COUNTERS pmc;
                if (GetProcessMemoryInfo(hProcess, &pmc, sizeof(pmc))) {
                    proc.memory_bytes = pmc.WorkingSetSize;
                }
                CloseHandle(hProcess);
            }
            
            processes.push_back(proc);
        } while (Process32Next(snapshot, &pe32));
    }
    
    CloseHandle(snapshot);
    
    // Sort
    if (sort_by == "memory") {
        std::sort(processes.begin(), processes.end(), 
            [](const ProcessInfo& a, const ProcessInfo& b) {
                return a.memory_bytes > b.memory_bytes;
            });
    } else if (sort_by == "pid") {
        std::sort(processes.begin(), processes.end(),
            [](const ProcessInfo& a, const ProcessInfo& b) {
                return a.pid < b.pid;
            });
    } else if (sort_by == "name") {
        std::sort(processes.begin(), processes.end(),
            [](const ProcessInfo& a, const ProcessInfo& b) {
                return a.name < b.name;
            });
    }
    
    if (static_cast<int>(processes.size()) > limit) {
        processes.resize(limit);
    }
    
    return processes;
}

ProcessInfo SystemInfo::getProcessById(int pid) {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!hProcess) {
        throw NotFoundException("Process not found: " + std::to_string(pid));
    }
    
    ProcessInfo proc;
    proc.pid = pid;
    
    char name[MAX_PATH];
    if (GetModuleBaseNameA(hProcess, NULL, name, sizeof(name))) {
        proc.name = name;
    }
    
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(hProcess, &pmc, sizeof(pmc))) {
        proc.memory_bytes = pmc.WorkingSetSize;
    }
    
    proc.status = "running";
    
    CloseHandle(hProcess);
    return proc;
}

std::vector<NetworkInterface> SystemInfo::getNetworkInterfaces() {
    std::vector<NetworkInterface> interfaces;
    
    ULONG bufLen = 0;
    GetAdaptersAddresses(AF_UNSPEC, 0, NULL, NULL, &bufLen);
    
    std::vector<BYTE> buffer(bufLen);
    PIP_ADAPTER_ADDRESSES adapters = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());
    
    if (GetAdaptersAddresses(AF_UNSPEC, 0, NULL, adapters, &bufLen) != NO_ERROR) {
        throw SystemException("Failed to get network adapters");
    }
    
    for (PIP_ADAPTER_ADDRESSES adapter = adapters; adapter; adapter = adapter->Next) {
        NetworkInterface iface;
        
        // Convert wide string to narrow
        char name[256];
        WideCharToMultiByte(CP_UTF8, 0, adapter->FriendlyName, -1, name, sizeof(name), NULL, NULL);
        iface.name = name;
        
        // Get IP address
        for (PIP_ADAPTER_UNICAST_ADDRESS ua = adapter->FirstUnicastAddress; ua; ua = ua->Next) {
            if (ua->Address.lpSockaddr->sa_family == AF_INET) {
                sockaddr_in* sa = reinterpret_cast<sockaddr_in*>(ua->Address.lpSockaddr);
                char ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));
                iface.ip_address = ip;
                break;
            }
        }
        
        // MAC address
        if (adapter->PhysicalAddressLength > 0) {
            char mac[18];
            snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
                adapter->PhysicalAddress[0], adapter->PhysicalAddress[1],
                adapter->PhysicalAddress[2], adapter->PhysicalAddress[3],
                adapter->PhysicalAddress[4], adapter->PhysicalAddress[5]);
            iface.mac_address = mac;
        }
        
        iface.is_up = (adapter->OperStatus == IfOperStatusUp);
        iface.bytes_sent = 0;
        iface.bytes_recv = 0;
        
        // Get network statistics using GetIfTable2
        PMIB_IF_TABLE2 ifTable = nullptr;
        if (GetIfTable2(&ifTable) == NO_ERROR) {
            for (ULONG i = 0; i < ifTable->NumEntries; ++i) {
                MIB_IF_ROW2& row = ifTable->Table[i];
                if (row.InterfaceIndex == adapter->IfIndex) {
                    iface.bytes_sent = row.OutOctets;
                    iface.bytes_recv = row.InOctets;
                    break;
                }
            }
            FreeMibTable(ifTable);
        }
        
        interfaces.push_back(iface);
    }
    
    return interfaces;
}

std::vector<DiskInfo> SystemInfo::getDiskInfo() {
    std::vector<DiskInfo> disks;
    
    DWORD drives = GetLogicalDrives();
    char drive[] = "A:\\";
    
    for (int i = 0; i < 26; ++i) {
        if (drives & (1 << i)) {
            drive[0] = 'A' + i;
            
            UINT type = GetDriveTypeA(drive);
            if (type == DRIVE_FIXED || type == DRIVE_REMOVABLE) {
                DiskInfo disk;
                disk.mount_point = drive;
                
                ULARGE_INTEGER freeBytesAvailable, totalBytes, totalFreeBytes;
                if (GetDiskFreeSpaceExA(drive, &freeBytesAvailable, &totalBytes, &totalFreeBytes)) {
                    disk.total_bytes = totalBytes.QuadPart;
                    disk.free_bytes = totalFreeBytes.QuadPart;
                    disk.used_bytes = disk.total_bytes - disk.free_bytes;
                    disk.usage_percent = static_cast<double>(disk.used_bytes) / disk.total_bytes * 100.0;
                }
                
                char fsName[MAX_PATH];
                if (GetVolumeInformationA(drive, NULL, 0, NULL, NULL, NULL, fsName, sizeof(fsName))) {
                    disk.filesystem = fsName;
                }
                
                disks.push_back(disk);
            }
        }
    }
    
    return disks;
}

#else
// Linux implementations

CpuInfo SystemInfo::getCpuInfo() {
    CpuInfo info;
    
    std::ifstream cpuinfo("/proc/cpuinfo");
    std::string line;
    int cores = 0;
    
    while (std::getline(cpuinfo, line)) {
        if (line.find("model name") != std::string::npos) {
            size_t pos = line.find(':');
            if (pos != std::string::npos) {
                info.model = line.substr(pos + 2);
            }
        } else if (line.find("cpu MHz") != std::string::npos) {
            size_t pos = line.find(':');
            if (pos != std::string::npos) {
                info.frequency_mhz = std::stod(line.substr(pos + 2));
            }
        } else if (line.find("processor") != std::string::npos) {
            cores++;
        }
    }
    
    info.cores = cores;
    info.threads = cores;
    info.usage_percent = calculateCpuUsage();
    
    return info;
}

double SystemInfo::calculateCpuUsage() {
    static long long lastTotal = 0, lastIdle = 0;
    
    std::ifstream stat("/proc/stat");
    std::string line;
    std::getline(stat, line);
    
    std::istringstream iss(line);
    std::string cpu;
    long long user, nice, system, idle, iowait, irq, softirq;
    iss >> cpu >> user >> nice >> system >> idle >> iowait >> irq >> softirq;
    
    long long total = user + nice + system + idle + iowait + irq + softirq;
    long long idleTime = idle + iowait;
    
    if (lastTotal == 0) {
        lastTotal = total;
        lastIdle = idleTime;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return calculateCpuUsage();
    }
    
    long long totalDiff = total - lastTotal;
    long long idleDiff = idleTime - lastIdle;
    
    lastTotal = total;
    lastIdle = idleTime;
    
    if (totalDiff == 0) return 0.0;
    return (1.0 - static_cast<double>(idleDiff) / totalDiff) * 100.0;
}

MemoryInfo SystemInfo::getMemoryInfo() {
    MemoryInfo info;
    
    struct sysinfo si;
    if (sysinfo(&si) != 0) {
        throw SystemException("Failed to get memory info");
    }
    
    info.total_bytes = si.totalram * si.mem_unit;
    info.available_bytes = si.freeram * si.mem_unit;
    info.used_bytes = info.total_bytes - info.available_bytes;
    info.usage_percent = static_cast<double>(info.used_bytes) / info.total_bytes * 100.0;
    
    return info;
}

std::vector<ProcessInfo> SystemInfo::getProcessList(int limit, const std::string& sort_by) {
    std::vector<ProcessInfo> processes;
    
    DIR* dir = opendir("/proc");
    if (!dir) {
        throw SystemException("Failed to open /proc");
    }
    
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_type != DT_DIR) continue;
        
        int pid = 0;
        try {
            pid = std::stoi(entry->d_name);
        } catch (...) {
            continue;
        }
        
        ProcessInfo proc;
        proc.pid = pid;
        
        // Read process name
        std::string commPath = "/proc/" + std::string(entry->d_name) + "/comm";
        std::ifstream commFile(commPath);
        if (commFile) {
            std::getline(commFile, proc.name);
        }
        
        // Read memory info
        std::string statmPath = "/proc/" + std::string(entry->d_name) + "/statm";
        std::ifstream statmFile(statmPath);
        if (statmFile) {
            long pages;
            statmFile >> pages;
            proc.memory_bytes = pages * sysconf(_SC_PAGESIZE);
        }
        
        // Read status
        std::string statusPath = "/proc/" + std::string(entry->d_name) + "/status";
        std::ifstream statusFile(statusPath);
        std::string line;
        while (std::getline(statusFile, line)) {
            if (line.find("State:") != std::string::npos) {
                char state = line[7];
                switch (state) {
                    case 'R': proc.status = "running"; break;
                    case 'S': proc.status = "sleeping"; break;
                    case 'D': proc.status = "disk_sleep"; break;
                    case 'Z': proc.status = "zombie"; break;
                    case 'T': proc.status = "stopped"; break;
                    default: proc.status = "unknown";
                }
                break;
            }
        }
        
        processes.push_back(proc);
    }
    
    closedir(dir);
    
    // Sort
    if (sort_by == "memory") {
        std::sort(processes.begin(), processes.end(),
            [](const ProcessInfo& a, const ProcessInfo& b) {
                return a.memory_bytes > b.memory_bytes;
            });
    } else if (sort_by == "pid") {
        std::sort(processes.begin(), processes.end(),
            [](const ProcessInfo& a, const ProcessInfo& b) {
                return a.pid < b.pid;
            });
    } else if (sort_by == "name") {
        std::sort(processes.begin(), processes.end(),
            [](const ProcessInfo& a, const ProcessInfo& b) {
                return a.name < b.name;
            });
    }
    
    if (static_cast<int>(processes.size()) > limit) {
        processes.resize(limit);
    }
    
    return processes;
}

ProcessInfo SystemInfo::getProcessById(int pid) {
    std::string procPath = "/proc/" + std::to_string(pid);
    
    std::ifstream commFile(procPath + "/comm");
    if (!commFile) {
        throw NotFoundException("Process not found: " + std::to_string(pid));
    }
    
    ProcessInfo proc;
    proc.pid = pid;
    std::getline(commFile, proc.name);
    
    std::ifstream statmFile(procPath + "/statm");
    if (statmFile) {
        long pages;
        statmFile >> pages;
        proc.memory_bytes = pages * sysconf(_SC_PAGESIZE);
    }
    
    proc.status = "running";
    
    return proc;
}

std::vector<NetworkInterface> SystemInfo::getNetworkInterfaces() {
    std::vector<NetworkInterface> interfaces;
    
    struct ifaddrs* ifaddr;
    if (getifaddrs(&ifaddr) == -1) {
        throw SystemException("Failed to get network interfaces");
    }
    
    for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == nullptr) continue;
        
        if (ifa->ifa_addr->sa_family == AF_INET) {
            NetworkInterface iface;
            iface.name = ifa->ifa_name;
            
            char ip[INET_ADDRSTRLEN];
            struct sockaddr_in* sa = reinterpret_cast<struct sockaddr_in*>(ifa->ifa_addr);
            inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));
            iface.ip_address = ip;
            
            iface.is_up = (ifa->ifa_flags & IFF_UP) != 0;
            iface.mac_address = "";
            iface.bytes_sent = 0;
            iface.bytes_recv = 0;
            
            // Read network stats
            std::string statsPath = "/sys/class/net/" + iface.name + "/statistics/";
            std::ifstream rxFile(statsPath + "rx_bytes");
            std::ifstream txFile(statsPath + "tx_bytes");
            if (rxFile) rxFile >> iface.bytes_recv;
            if (txFile) txFile >> iface.bytes_sent;
            
            interfaces.push_back(iface);
        }
    }
    
    freeifaddrs(ifaddr);
    return interfaces;
}

std::vector<DiskInfo> SystemInfo::getDiskInfo() {
    std::vector<DiskInfo> disks;
    
    std::ifstream mounts("/proc/mounts");
    std::string line;
    
    while (std::getline(mounts, line)) {
        std::istringstream iss(line);
        std::string device, mountPoint, fsType;
        iss >> device >> mountPoint >> fsType;
        
        if (device[0] != '/' || mountPoint.find("/snap") != std::string::npos) {
            continue;
        }
        
        struct statvfs stat;
        if (statvfs(mountPoint.c_str(), &stat) != 0) {
            continue;
        }
        
        DiskInfo disk;
        disk.mount_point = mountPoint;
        disk.filesystem = fsType;
        disk.total_bytes = stat.f_blocks * stat.f_frsize;
        disk.free_bytes = stat.f_bfree * stat.f_frsize;
        disk.used_bytes = disk.total_bytes - disk.free_bytes;
        disk.usage_percent = disk.total_bytes > 0 
            ? static_cast<double>(disk.used_bytes) / disk.total_bytes * 100.0 
            : 0.0;
        
        disks.push_back(disk);
    }
    
    return disks;
}

#endif

} // namespace sysmon
