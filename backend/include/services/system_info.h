#pragma once

#include <vector>
#include "common/types.h"

namespace sysmon {

class SystemInfo {
public:
    static CpuInfo getCpuInfo();
    static MemoryInfo getMemoryInfo();
    static std::vector<ProcessInfo> getProcessList(int limit = 100, const std::string& sort_by = "memory");
    static ProcessInfo getProcessById(int pid);
    static std::vector<NetworkInterface> getNetworkInterfaces();
    static std::vector<DiskInfo> getDiskInfo();

private:
    static double calculateCpuUsage();
};

} // namespace sysmon
