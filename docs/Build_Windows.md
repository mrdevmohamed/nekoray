在 Windows 下编译 Wasla

### git clone 源码

```
git clone https://github.com/mrdevmohamed/wasla.git --recursive
```

### 安装 Visual Studio

从微软官网安装，可以使用 2019 和 2022 版本，安装 Win32 C++ 开发环境。

安装好后可以在「开始」菜单找到 `x64 Native Tools Command Prompt`

本文之后的命令均在该 cmd 内执行。`cmake` `ninja` 等工具使用 VS 自带的即可。

### 下载 Qt SDK

目前 Windows Release 使用的版本是 Qt 6.7.2（MSVC 2022 64-bit）。

从 Qt 官网安装器安装 Qt 6.7.2，勾选 `qtbase` `qtsvg` `qttools`；
或使用 CI 所用的 [install-qt-action](https://github.com/jurplel/install-qt-action)
（`version: 6.7.2`，`arch: win64_msvc2022_64`，`modules: qtbase qtsvg qttools`）。

安装完成后，将 Qt 的 `bin` 目录添加到环境变量（`Qt6_DIR` 环境变量也可
供 CMake 查找 Qt）。不要使用旧的 MatsuriDayo Qt 运行时压缩包或任何 Qt 5.x 版本。

### C++ 部分编译

#### 编译安装 C/C++ 依赖

（这一步可能要挂梯）

```shell
bash ./libs/build_deps_all.sh
```

目前只有 bash 脚本，没有批处理或 powershell，如果 Windows 没有带 bash 建议自行安装。

CMake 参数等细节与 Linux 大同小异，有问题可以参照 Build_Linux 文档。

#### 编译本体

请根据你的 QT Sdk 的位置替换命令

```shell
mkdir build
cd build
cmake -GNinja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=D:/path/to/qt/6.7.2/msvc2022_64 ..
ninja
```

编译完成后得到 `wasla.exe`

最后运行 `windeployqt wasla.exe` 自动复制所需 DLL 等文件到当前目录

### Go 部分编译

请看 [Build_Core.md](./Build_Core.md)
