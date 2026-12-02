# PurrMo — Windows GPU Optical-Flow Slow-Motion & High-FPS Studio

PurrMo is a native Windows 10/11 C++17 / Qt 6 desktop video studio that weaves smooth intermediate frames using bidirectional pyramidal DIS optical flow across **NVIDIA, AMD, Intel, or multi-core CPU**—while automatically pairing with your Windows GPU driver's hardware H.264 encoder (`NVENC`, `AMD AMF`, `Intel Quick Sync`, or `libx264`).

> Pure Windows / desktop CMake project (`PurrMo-Windows`) with automated GitHub Actions MSVC CI/CD builds. For the native Linux edition, see [PurrMo-Linux](https://github.com/Kuldeep-Dilliwar/PurrMo-Linux).

---

## Download Portable Windows App (CI/CD Builds)

Every push builds and verifies a self-contained portable `.zip` (`PurrMo.exe` + Qt 6 + FFmpeg + SQLite3 DLLs) via GitHub Actions:

1. Open the **Actions** tab or **Releases** page on GitHub.
2. Download `PurrMo-Windows-x64.zip`.
3. Extract and double-click **`PurrMo.exe`** — no extra SDKs required (only your normal NVIDIA / AMD / Intel display driver).

---

## Multi-GPU & Encoder Architecture

PurrMo separates **Optical Flow / Frame Warping** from **H.264 Encoding**, probing Windows hardware at startup and falling through tiers gracefully:

| Tier | Optical Flow & Frame Warp | Video Decode / Encode | Best For |
| :--- | :--- | :--- | :--- |
| **1. NVIDIA CUDA** *(optional local CUDA build)* | `CudaRenderEngine` (CUDA DIS + NV12 warp kernel) | NVDEC zero-copy + `h264_nvenc` | Maximum zero-copy throughput when built with CUDA Toolkit |
| **2. Universal GPU** *(default CI build)* | `GlComputeRenderEngine` (OpenGL 4.3+ Compute Shaders) | Multi-thread decode + `h264_nvenc` / `h264_amf` / `h264_qsv` | Any Windows PC with NVIDIA, AMD Radeon, or Intel GPU drivers (no CUDA SDK needed) |
| **3. Portable CPU** | `CpuRenderEngine` (persistent C++17 `RowParallelTeam`) | Multi-thread decode + `libx264` | Software fallback on VMs or older GPUs |

---

## Building Locally on Windows (MSVC + vcpkg + Qt 6)

### Prerequisites
- Visual Studio 2022 (`Desktop development with C++`) + CMake >= 3.24 + Ninja
- Qt 6 (`6.8+`, `Core`, `Gui`, `OpenGL`, `Network`, `Qml`, `Quick`, `QuickControls2`, `Multimedia`, `QuickShapes`, `imageformats`, `shadertools`)
- FFmpeg shared dev zip (`BtbN/FFmpeg-Builds` `win64-gpl-shared`) extracted to e.g. `C:\deps\ffmpeg`
- SQLite3 via vcpkg: `vcpkg install sqlite3:x64-windows`
- *(Optional)* NVIDIA CUDA Toolkit if you want to compile native CUDA kernels (`PURRMO_ENABLE_CUDA=ON`)

### Configure, Build & Test

```powershell
cmake -S . -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="C:/vcpkg/scripts/buildsystems/vcpkg.cmake" `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" `
  -DFFMPEG_ROOT="C:/deps/ffmpeg"

cmake --build build --parallel
.\build\purrmo_tests.exe
```

To bundle a standalone distributable folder:

```powershell
mkdir dist\PurrMo
copy build\purrmo.exe dist\PurrMo\PurrMo.exe
windeployqt --qmldir src/qml --release dist\PurrMo\PurrMo.exe
copy C:\deps\ffmpeg\bin\*.dll dist\PurrMo\
```

---

## Features & Quality Policy

- **Speed Presets**: `1x` FPS Boost (`60 / 120 / 240 fps`), `0.5x` (`2x` slower), `0.25x` (`4x` slower), `0.125x` (`8x` slower).
- **Zero-Compromise Original Quality**: Selecting **Original** retains native resolution and full `0.30 bpp` target bitrate (up to 80 Mbps), alongside **Full HD** (`1080p`) and **Compact** (`720p`) presets.
- **Native Windows UX**: Windows Explorer file picker & `Reveal in Explorer` (`SHOpenFolderAndSelectItems`), drag-and-drop, tray/Action Center notifications, single-instance named pipe, and multi-audio + multi-subtitle MP4 muxing.
- **Runtime Overrides**: `PURRMO_FORCE_BACKEND=cuda|gl|cpu` and `PURRMO_FORCE_ENCODER=nvenc|amf|qsv|x264`.

---

## License

Licensed under the terms of the [LICENSE](LICENSE) file (GNU GPL v3).
