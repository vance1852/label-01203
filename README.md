# System Monitor API

## How to Run

```bash
# 使用 Docker Compose 启动
docker-compose up -d --build

# 或本地编译运行
cd backend
mkdir build && cd build
cmake ..
cmake --build .
./system_monitor --port 8080
```

### Docker 运行说明

容器使用 `privileged: true` 和 `pid: host` 配置，原因：
- `privileged: true`：允许容器访问宿主机硬件信息（CPU、磁盘等）
- `pid: host`：共享宿主机 PID 命名空间，以读取宿主机进程列表

如在受限环境（如 Kubernetes）运行，可改用本地编译方式部署。

## Services

| 服务 | 端口 | 说明 |
|------|------|------|
| system-monitor | 8080 | 系统监控 API 服务 |

## 测试账号

本项目无需登录认证，API 接口可直接访问。

## 题目内容

帮我写一个通过内核读取数据的C++代码

---

## 项目介绍

跨平台系统监控 HTTP API 服务，通过系统内核接口读取硬件和系统信息，支持 Windows 和 Linux。

### 技术栈

- C++17
- 自实现 HTTP Server
- 自实现 JSON 序列化库
- CMake（构建系统）
- Docker（容器化部署，支持 ARM/X86 多架构）

### 内核数据来源

| 平台 | 数据类型 | 内核接口 |
|------|----------|----------|
| Windows | CPU | GetSystemTimes, Registry |
| Windows | 内存 | GlobalMemoryStatusEx |
| Windows | 进程 | CreateToolhelp32Snapshot, GetProcessMemoryInfo |
| Windows | 网络 | GetAdaptersAddresses, GetIfTable2 |
| Windows | 磁盘 | GetLogicalDrives, GetDiskFreeSpaceEx |
| Linux | CPU | /proc/stat, /proc/cpuinfo |
| Linux | 内存 | sysinfo() |
| Linux | 进程 | /proc/[pid]/stat, /proc/[pid]/statm |
| Linux | 网络 | getifaddrs(), /sys/class/net/*/statistics |
| Linux | 磁盘 | /proc/mounts, statvfs() |

### API 接口

| 接口 | 方法 | 说明 |
|------|------|------|
| `/api/health` | GET | 健康检查 |
| `/api/system` | GET | 获取所有系统信息 |

### 请求参数

| 参数 | 类型 | 说明 |
|------|------|------|
| `process_limit` | int | 进程列表数量限制 (1-1000, 默认 100) |
| `process_sort` | string | 进程排序字段 (memory/pid/name) |

### 响应示例

```json
{
  "code": 200,
  "message": "success",
  "data": {
    "cpu": {
      "model": "11th Gen Intel(R) Core(TM) i5-1135G7 @ 2.40GHz",
      "cores": 8,
      "threads": 8,
      "frequency_mhz": 2400.0,
      "usage_percent": 15.5
    },
    "memory": {
      "total_bytes": 17179869184,
      "available_bytes": 8589934592,
      "used_bytes": 8589934592,
      "usage_percent": 50.0,
      "total_gb": 16.0,
      "used_gb": 8.0
    },
    "processes": [
      {
        "pid": 1234,
        "name": "process_name",
        "memory_bytes": 104857600,
        "memory_mb": 100.0,
        "status": "running"
      }
    ],
    "network": [
      {
        "name": "eth0",
        "ip_address": "192.168.1.100",
        "mac_address": "00:11:22:33:44:55",
        "bytes_sent": 1024000,
        "bytes_recv": 2048000,
        "is_up": true
      }
    ],
    "disks": [
      {
        "mount_point": "/",
        "filesystem": "ext4",
        "total_bytes": 107374182400,
        "used_bytes": 53687091200,
        "free_bytes": 53687091200,
        "usage_percent": 50.0,
        "total_gb": 100.0,
        "free_gb": 50.0
      }
    ]
  }
}
```

### 测试用例

```bash
# 健康检查
curl http://localhost:8080/api/health

# 获取所有系统信息
curl http://localhost:8080/api/system

# 限制进程数量为10，按内存排序
curl "http://localhost:8080/api/system?process_limit=10&process_sort=memory"

# 按PID排序
curl "http://localhost:8080/api/system?process_limit=50&process_sort=pid"

# 按进程名排序
curl "http://localhost:8080/api/system?process_limit=20&process_sort=name"

# 测试参数校验 - 无效limit（应返回400错误）
curl "http://localhost:8080/api/system?process_limit=-1"

# 测试参数校验 - limit超出范围（应返回400错误）
curl "http://localhost:8080/api/system?process_limit=9999"

# 测试参数校验 - 无效sort_by（应返回400错误）
curl "http://localhost:8080/api/system?process_sort=invalid"

# 测试404 - 不存在的接口
curl http://localhost:8080/api/notfound
```

### 项目结构

```
├── docker-compose.yml
├── README.md
└── backend/
    ├── CMakeLists.txt
    ├── Dockerfile
    ├── include/
    │   ├── common/
    │   ├── handlers/
    │   ├── http/
    │   ├── json/
    │   ├── middleware/
    │   ├── services/
    │   └── utils/
    └── src/
        ├── main.cpp
        ├── server.cpp
        ├── handlers/
        ├── http/
        ├── middleware/
        ├── services/
        └── utils/
```
