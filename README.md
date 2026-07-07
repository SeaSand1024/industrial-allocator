# Industrial-Grade Memory Allocator

> 基于《深入理解计算机系统》第9章的高性能内存分配器

## 特性

### 核心功能
- **分层内存管理**: Segregated Free Lists 按大小分类管理
- **线程本地缓存**: 类似 tcmalloc 的线程本地分配
- **邻近块合并**: Coalescing 减少碎片
- **Slab 分配**: 批量预分配优化性能

### 性能优化
- **无锁/少锁**: 线程本地分配减少竞争
- **缓存友好**: LIFO Free List 提高缓存命中率
- **批量操作**: Slab 预分配减少系统调用
- **对齐保证**: 16字节对齐优化访问

### 安全特性
- **Magic 验证**: 块完整性检测
- **大小类隔离**: 溢出检测
- **统计追踪**: 内存使用可视化

## 架构

```
┌─────────────────────────────────────────────────────────────┐
│                     Application                             │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                  Thread-Local Cache                        │
│  ┌──────┬──────┬──────┬──────┬──────┐                    │
│  │ Bin0 │ Bin1 │ Bin2 │ Bin3 │ ... │  (per size class)    │
│  └──────┴──────┴──────┴──────┴──────┘                    │
└─────────────────────────────────────────────────────────────┘
                              │ Cache Miss
                              ▼
┌─────────────────────────────────────────────────────────────┐
│              Global Segregated Free Lists                   │
│  ┌──────┬──────┬──────┬──────┬──────┐                    │
│  │List0 │List1 │List2 │List3 │ ... │  (44 size classes)  │
│  └──────┴──────┴──────┴──────┴──────┘                    │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                    Slab Allocator                         │
│  ┌─────────┐ ┌─────────┐ ┌─────────┐                      │
│  │ Slab 1  │ │ Slab 2  │ │ Slab 3  │  (page-sized)       │
│  │ 64B×64 │ │128B×32 │ │256B×16 │                      │
│  └─────────┘ └─────────┘ └─────────┘                      │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                    OS Memory (mmap)                        │
└─────────────────────────────────────────────────────────────┘
```

## 快速开始

### 编译
```bash
cd industrial_allocator
make
```

### 运行测试
```bash
make tests
./bin/test_allocator
```

### 运行基准测试
```bash
make benchmark
./bin/benchmark
```

### 在代码中使用

```c
#include "allocator.h"

// 初始化
allocator_init(0);  // 0 = 无限制

// 分配
void* p = allocator_malloc(1024);
void* p2 = allocator_calloc(100, 8);

// 重新分配
p = allocator_realloc(p, 2048);

// 释放
allocator_free(p);

// 获取统计
const allocator_stats_t* stats = allocator_get_stats();
printf("Allocated: %lu bytes\n", stats->current_allocated);

// 关闭
allocator_shutdown();
```

## API 参考

| 函数 | 说明 |
|------|------|
| `allocator_init()` | 初始化分配器 |
| `allocator_malloc()` | 分配内存 |
| `allocator_calloc()` | 分配并清零 |
| `allocator_realloc()` | 重新分配 |
| `allocator_free()` | 释放内存 |
| `allocator_memalign()` | 对齐分配 |
| `allocator_get_stats()` | 获取统计 |
| `allocator_dump()` | 打印状态 |

## 大小类 (Size Classes)

| 范围 | 类数 | 典型大小 |
|------|------|----------|
| 16-32B | 2 | 16, 32 |
| 48-128B | 4 | 48, 64, 96, 128 |
| 192-512B | 4 | 192, 256, 320, 384, 512 |
| 768-4096B | 5 | 768, 1024, 1536, 2048, 3072, 4096 |
| 4KB-256KB | 12 | 4K, 6K, 8K, 12K, 16K, 24K, 32K, 48K, 64K, 96K, 128K, 192K, 256K |

## 性能基准

### 运行基准测试

```bash
# 快速测试 (200K ops, 4 threads)
make benchmark

# 完整测试 (1M ops, 8 threads)
make bench-full

# 包含可视化的完整流程
make bench-visualize
```

### 可视化工具

基准测试输出会自动解析并生成图表：

```bash
python3 benchmarks/visualize_benchmark.py benchmark_output.txt
```

生成的图表：
- `slab_performance.png` - Slab分配器吞吐量对比
- `multithreaded_scaling.png` - 多线程扩展性
- `working_set.png` - 工作集行为
- `latency_comparison.png` - 平均延迟对比

### 典型测试结果 (darwin/arm64)

> 注: 当前为开发版本，未经最终优化

| 测试 | 工业分配器 | glibc | 状态 |
|------|----------|-------|------|
| 单线程 alloc-free对 (64B) | ~1.3M ops/s | ~1.9G ops/s | 优化中 |
| 顺序分配 (64B) | ~13K ops/s | ~24M ops/s | Slab bug修复中 |
| 多线程 4×100K | ~200M ops/s | ~935M ops/s | 锁优化中 |
| 工作集100 | ~5.6K ops/s | ~30M ops/s | 优化中 |

## 与 CSAPP 的对应

| 章节概念 | 实现位置 |
|----------|----------|
| 9.8 动态内存分配 | `allocator.c` |
| 空闲链表 | `free_list_insert/remove` |
| 合并空闲块 | `coalesce()` |
| 放置策略 | Segregated lists |
| 分离空闲链表 | `size_class` 管理 |
| 伙伴系统 | Slab 预分配 |

## 项目结构

```
industrial_allocator/
├── include/
│   └── allocator.h       # 公共 API
├── src/
│   └── allocator.c      # 核心实现
├── tests/
│   └── test_allocator.c # 测试套件
├── benchmarks/
│   └── benchmark.c      # 性能测试
├── Makefile
├── README.md
└── docs/
    └── design.md        # 设计文档
```

## 限制

- 目前不支持 64KB 以上单块分配
- 线程本地缓存有大小限制
- 尚无垃圾回收机制

## 许可

MIT License
