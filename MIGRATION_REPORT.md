# OpenMPI MUSA 迁移报告

## 项目概述
- **原始项目**: Open MPI (ompi) - 开源 MPI 实现
- **原始分支**: `official-ompi` (main)
- **迁移分支**: `musa-ompi`
- **迁移目标**: 添加摩尔线程 MUSA GPU 加速器支持

## 迁移方案

OpenMPI 采用 MCA (Modular Component Architecture) 组件化架构，GPU 支持通过 `accelerator` 框架组件实现。迁移方案是参照已有的 CUDA accelerator 组件，创建对应的 MUSA accelerator 组件，使用 MUSA Driver API (`mu*` 前缀) 替换 CUDA Driver API (`cu*` 前缀)。

### API 映射关系

| CUDA Driver API | MUSA Driver API |
|----------------|-----------------|
| `#include <cuda.h>` | `#include <musa.h>` |
| `CUresult` | `MUresult` |
| `CUdeviceptr` | `MUdeviceptr` |
| `CUstream` | `MUstream` |
| `CUevent` | `MUevent` |
| `CUcontext` | `MUcontext` |
| `CUdevice` | `MUdevice` |
| `CUmemorytype` | `MUmemorytype` |
| `CUipcMemHandle` | `MUipcMemHandle` |
| `CUipcEventHandle` | `MUipcEventHandle` |
| `CUDA_SUCCESS` | `MUSA_SUCCESS` |
| `CUDA_ERROR_*` | `MUSA_ERROR_*` |
| `CU_MEMORYTYPE_*` | `MU_MEMORYTYPE_*` |
| `CU_POINTER_ATTRIBUTE_*` | `MU_POINTER_ATTRIBUTE_*` |
| `CU_EVENT_*` | `MU_EVENT_*` |
| `CU_IPC_*` | `MU_IPC_*` |
| `CU_DEVICE_ATTRIBUTE_*` | `MU_DEVICE_ATTRIBUTE_*` |
| `cu*()` 函数调用 | `mu*()` 函数调用 |

## 新增文件

### MUSA Accelerator 组件 (`opal/mca/accelerator/musa/`)
| 文件 | 说明 |
|------|------|
| `accelerator_musa.h` | 组件头文件，定义 MUSA 加速器数据结构 |
| `accelerator_musa.c` | 组件主模块，实现 accelerator 框架全部接口 |
| `accelerator_musa_component.c` | 组件注册、初始化、延迟初始化、终结化 |
| `Makefile.am` | Automake 构建文件 |
| `configure.m4` | 组件级 autoconf 配置 |
| `help-accelerator-musa.txt` | 错误/警告帮助文本 |

### MUSA 构建检测 (`config/`)
| 文件 | 说明 |
|------|------|
| `opal_check_musa.m4` | MUSA SDK 检测宏，检查 musa.h、libmusa、VMM/IPC/GetAttributes 支持 |

### MPI 扩展接口 (`ompi/mpiext/musa/`)
| 文件 | 说明 |
|------|------|
| `Makefile.am` | 顶层 Makefile |
| `configure.m4` | 扩展配置宏 |
| `c/Makefile.am` | C 绑定 Makefile |
| `c/mpiext_musa.c` | `MPIX_Query_musa_support()` 实现 |
| `c/mpiext_musa_c.h.in` | 公开头文件模板 |

## 修改文件

| 文件 | 修改内容 |
|------|----------|
| `configure.ac` | 添加 `libmca_opal_common_musa_so_version` 变量 |
| `config/opal_mca.m4` | 在 DSO 默认列表中添加 `accelerator-musa` |
| `opal/runtime/opal_params_core.h` | 添加 `opal_built_with_musa_support`、`opal_musa_support`、`opal_musa_runtime_initialized` 声明 |
| `opal/runtime/opal_params_core.c` | 添加上述变量的定义和 MCA 参数注册 |

## 特殊处理

1. **muMemPoolGetAccess 不可用**: MUSA SDK 中 `muMemPoolGetAccess` 被注释掉，因此 `accelerator_musa_check_mpool()` 直接返回 0（禁用内存池指针检测）
2. **VMM 支持**: 通过 `OPAL_MUSA_VMM_SUPPORT` 宏条件编译，依赖 MUSA SDK 中 `MU_MEM_LOCATION_TYPE_HOST_NUMA` 的存在
3. **GetAttributes 支持**: 通过 `OPAL_MUSA_GET_ATTRIBUTES` 宏条件编译，依赖 `muPointerGetAttributes` 函数的存在

## 编译验证结果

- **configure**: 成功检测到 MUSA 支持 (`MUSA support: yes`)
- **make**: 全部编译通过，生成 `mca_accelerator_musa.so` 动态库
- **make check**: 所有测试通过 (0 FAIL)
- **ompi_info**: 正确显示 MUSA 加速器组件和 MCA 参数

## 在新环境中编译运行的命令

### 前提条件
- MUSA SDK 已安装（默认路径 `/usr/local/musa`）
- `libmusa.so` 在系统库路径或 `/usr/lib/x86_64-linux-gnu/`
- 系统已安装 `gcc`, `make`, `autoconf`, `automake`, `libtool`, `flex`, `perl`

### 编译步骤

```bash
# 1. 克隆仓库并切换到 musa 分支
git clone <repo_url> ompi
cd ompi
git checkout musa-ompi
git submodule update --init --recursive

# 2. 生成构建系统
perl autogen.pl

# 3. 创建构建目录并配置
mkdir build && cd build
../configure --with-musa=/usr/local/musa \
             --with-musa-libdir=/usr/lib/x86_64-linux-gnu \
             --enable-mpiext=musa \
             --prefix=/usr/local

# 4. 编译（使用所有 CPU 核心）
make -j$(nproc)

# 5. 安装
make install

# 6. 验证 MUSA 支持
ompi_info --parsable --all | grep musa

# 7. 运行测试
make check

# 8. 使用 MUSA 加速器运行 MPI 程序
mpirun --allow-run-as-root -np 2 --mca accelerator musa <your_program>
```

## 迁移统计

- 新增文件: 12 个
- 修改文件: 4 个
- 新增代码行数: ~2000 行
- 修改代码行数: ~30 行
