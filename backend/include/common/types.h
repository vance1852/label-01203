#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace sysmon {

struct CpuInfo {
    std::string model;
    int cores;
    int threads;
    double frequency_mhz;
    double usage_percent;
};

struct MemoryInfo {
    uint64_t total_bytes;
    uint64_t available_bytes;
    uint64_t used_bytes;
    double usage_percent;
};

struct ProcessInfo {
    int pid;
    std::string name;
    uint64_t memory_bytes;
    std::string status;
};

struct NetworkInterface {
    std::string name;
    std::string ip_address;
    std::string mac_address;
    uint64_t bytes_sent;
    uint64_t bytes_recv;
    bool is_up;
};

struct DiskInfo {
    std::string mount_point;
    std::string filesystem;
    uint64_t total_bytes;
    uint64_t used_bytes;
    uint64_t free_bytes;
    double usage_percent;
};

} // namespace sysmon
