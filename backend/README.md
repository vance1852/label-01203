# System Monitor API

跨平台系统监控 HTTP API 服务，通过内核接口读取系统信息。

## 功能

- CPU 信息（型号、核心数、频率、使用率）
- 内存信息（总量、可用、已用、使用率）
- 进程列表（支持分页、排序）
- 网络接口信息（IP、MAC、流量统计）
- 磁盘信息（挂载点、容量、使用率）

## 构建

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## 运行

```bash
./system_monitor --port 8080
```

## API 接口

| 接口 | 方法 | 说明 |
|------|------|------|
| `/api/health` | GET | 健康检查 |
| `/api/system` | GET | 获取所有系统信息 |

### 参数

- `process_limit`: 进程列表数量限制 (1-1000, 默认 100)
- `process_sort`: 进程排序字段 (memory/pid/name, 默认 memory)

## 响应格式

```json
{
  "code": 200,
  "message": "success",
  "data": {
    "cpu": { ... },
    "memory": { ... },
    "processes": [ ... ],
    "network": [ ... ],
    "disks": [ ... ]
  }
}
```
