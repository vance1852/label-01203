#include "handlers/system_handler.h"
#include "services/system_info.h"
#include "middleware/exception_handler.h"
#include "utils/response.h"
#include "utils/validator.h"
#include "json/json.h"

namespace sysmon {

void SystemHandler::getAll(const http::Request& req, http::Response& res) {
    ExceptionHandler::wrap(req, res, [&]() {
        // Validate process list parameters
        int limit = Validator::validateLimit(
            req.has_param("process_limit") ? req.get_param_value("process_limit") : "",
            100, 1000);

        std::string sort_by = Validator::validateSortBy(
            req.has_param("process_sort") ? req.get_param_value("process_sort") : "",
            {"memory", "pid", "name"});

        // Gather all system info
        auto cpuInfo = SystemInfo::getCpuInfo();
        auto memoryInfo = SystemInfo::getMemoryInfo();
        auto processes = SystemInfo::getProcessList(limit, sort_by);
        auto networkInterfaces = SystemInfo::getNetworkInterfaces();
        auto diskInfo = SystemInfo::getDiskInfo();

        // Build CPU JSON
        json::Value cpuData = {
            {"model", cpuInfo.model},
            {"cores", cpuInfo.cores},
            {"threads", cpuInfo.threads},
            {"frequency_mhz", cpuInfo.frequency_mhz},
            {"usage_percent", cpuInfo.usage_percent}
        };

        // Build Memory JSON
        json::Value memoryData = {
            {"total_bytes", static_cast<int64_t>(memoryInfo.total_bytes)},
            {"available_bytes", static_cast<int64_t>(memoryInfo.available_bytes)},
            {"used_bytes", static_cast<int64_t>(memoryInfo.used_bytes)},
            {"usage_percent", memoryInfo.usage_percent},
            {"total_gb", static_cast<double>(memoryInfo.total_bytes) / (1024.0 * 1024.0 * 1024.0)},
            {"used_gb", static_cast<double>(memoryInfo.used_bytes) / (1024.0 * 1024.0 * 1024.0)}
        };

        // Build Processes JSON
        json::Value processData = json::Value::array();
        for (const auto& proc : processes) {
            json::Value p = {
                {"pid", proc.pid},
                {"name", proc.name},
                {"memory_bytes", static_cast<int64_t>(proc.memory_bytes)},
                {"memory_mb", static_cast<double>(proc.memory_bytes) / (1024.0 * 1024.0)},
                {"status", proc.status}
            };
            processData.push_back(p);
        }

        // Build Network JSON
        json::Value networkData = json::Value::array();
        for (const auto& iface : networkInterfaces) {
            json::Value n = {
                {"name", iface.name},
                {"ip_address", iface.ip_address},
                {"mac_address", iface.mac_address},
                {"bytes_sent", static_cast<int64_t>(iface.bytes_sent)},
                {"bytes_recv", static_cast<int64_t>(iface.bytes_recv)},
                {"is_up", iface.is_up}
            };
            networkData.push_back(n);
        }

        // Build Disk JSON
        json::Value diskData = json::Value::array();
        for (const auto& disk : diskInfo) {
            json::Value d = {
                {"mount_point", disk.mount_point},
                {"filesystem", disk.filesystem},
                {"total_bytes", static_cast<int64_t>(disk.total_bytes)},
                {"used_bytes", static_cast<int64_t>(disk.used_bytes)},
                {"free_bytes", static_cast<int64_t>(disk.free_bytes)},
                {"usage_percent", disk.usage_percent},
                {"total_gb", static_cast<double>(disk.total_bytes) / (1024.0 * 1024.0 * 1024.0)},
                {"free_gb", static_cast<double>(disk.free_bytes) / (1024.0 * 1024.0 * 1024.0)}
            };
            diskData.push_back(d);
        }

        // Combine all data
        json::Value data = {
            {"cpu", cpuData},
            {"memory", memoryData},
            {"processes", processData},
            {"network", networkData},
            {"disks", diskData}
        };

        Response::success(res, data);
    });
}

} // namespace sysmon
