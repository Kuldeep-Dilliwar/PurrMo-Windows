cmake_minimum_required(VERSION 3.24)

option(PURRMO_ENABLE_CUDA "Enable NVIDIA CUDA acceleration when CUDA Toolkit is present" ON)
option(PURRMO_CUDA_PORTABLE "Compile portable multi-arch CUDA SASS/PTX instead of host-native GPU only" ON)
option(PURRMO_BUILD_TESTS "Build the PurrMo automated test suite" ON)

project(PurrMo VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)

set(PURRMO_USE_CUDA FALSE)
if(PURRMO_ENABLE_CUDA)
    if(NOT DEFINED CMAKE_CUDA_COMPILER)
        if(WIN32)
            if(DEFINED ENV{CUDA_PATH} AND EXISTS "$ENV{CUDA_PATH}/bin/nvcc.exe")
                set(CMAKE_CUDA_COMPILER "$ENV{CUDA_PATH}/bin/nvcc.exe")
            else()
                file(GLOB _PURRMO_WIN_NVCC
                    "C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/*/bin/nvcc.exe"
                )
                if(_PURRMO_WIN_NVCC)
                    list(SORT _PURRMO_WIN_NVCC ORDER DESCENDING)
                    list(GET _PURRMO_WIN_NVCC 0 CMAKE_CUDA_COMPILER)
                endif()
            endif()
        else()
            if(EXISTS "/opt/cuda/bin/nvcc")
                set(CMAKE_CUDA_COMPILER "/opt/cuda/bin/nvcc")
            elseif(EXISTS "/usr/local/cuda/bin/nvcc")
                set(CMAKE_CUDA_COMPILER "/usr/local/cuda/bin/nvcc")
            endif()
        endif()
    endif()

    if(WIN32 AND MSVC)
        if(NOT DEFINED ENV{CUDAFLAGS} OR NOT "$ENV{CUDAFLAGS}" MATCHES "allow-unsupported-compiler")
            set(ENV{CUDAFLAGS} "$ENV{CUDAFLAGS} -allow-unsupported-compiler -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH")
        endif()
        if(NOT DEFINED CMAKE_CUDA_FLAGS OR NOT CMAKE_CUDA_FLAGS MATCHES "allow-unsupported-compiler")
            string(APPEND CMAKE_CUDA_FLAGS " -allow-unsupported-compiler -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH")
        endif()
    endif()

    include(CheckLanguage)
    check_language(CUDA)
    if(CMAKE_CUDA_COMPILER)
        set(_PURRMO_AUTO_CUDA_ARCH FALSE)
        if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
            set(_PURRMO_AUTO_CUDA_ARCH TRUE)
            if(WIN32 OR PURRMO_CUDA_PORTABLE OR NOT EXISTS "/dev/nvidiactl")
                set(CMAKE_CUDA_ARCHITECTURES "75-real;80-real;86-real;89-real;89-virtual")
            else()
                set(CMAKE_CUDA_ARCHITECTURES "native")
            endif()
        endif()
        set(CMAKE_CUDA_STANDARD 17)
        set(CMAKE_CUDA_STANDARD_REQUIRED ON)
        enable_language(CUDA)
        if(_PURRMO_AUTO_CUDA_ARCH AND (WIN32 OR PURRMO_CUDA_PORTABLE) AND CMAKE_CUDA_COMPILER_VERSION VERSION_LESS "13.0")
            # CUDA 12.x supports Pascal (GTX 10-series SM 61) natively alongside Turing..Blackwell.
            set(CMAKE_CUDA_ARCHITECTURES "61-real;75-real;80-real;86-real;89-real;89-virtual")
        endif()
        find_package(CUDAToolkit QUIET)
        if(CUDAToolkit_FOUND)
            set(PURRMO_USE_CUDA TRUE)
        endif()
    endif()
endif()

set(PURRMO_USE_DBUS FALSE)
if(WIN32)
    find_package(Qt6 REQUIRED COMPONENTS
        Core
        Gui
        OpenGL
        Network
        Qml
        Quick
        QuickControls2
        Multimedia
    )
else()
    find_package(Qt6 REQUIRED COMPONENTS
        Core
        Gui
        OpenGL
        Network
        Qml
        Quick
        QuickControls2
        Multimedia
        DBus
    )
    set(PURRMO_USE_DBUS TRUE)
endif()
find_package(Qt6 QUIET COMPONENTS QuickShapes)
if(PURRMO_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
endif()

if(WIN32)
    set(_FFMPEG_HINTS)
    if(DEFINED FFMPEG_ROOT AND NOT FFMPEG_ROOT STREQUAL "")
        list(APPEND _FFMPEG_HINTS "${FFMPEG_ROOT}")
    endif()
    if(DEFINED ENV{FFMPEG_ROOT} AND NOT "$ENV{FFMPEG_ROOT}" STREQUAL "")
        list(APPEND _FFMPEG_HINTS "$ENV{FFMPEG_ROOT}")
    endif()

    find_path(FFMPEG_INCLUDE_DIR
        NAMES libavformat/avformat.h
        HINTS ${_FFMPEG_HINTS}
        PATH_SUFFIXES include
        REQUIRED
    )
    find_library(FFMPEG_AVFORMAT_LIB NAMES avformat libavformat HINTS ${_FFMPEG_HINTS} PATH_SUFFIXES lib bin REQUIRED)
    find_library(FFMPEG_AVCODEC_LIB NAMES avcodec libavcodec HINTS ${_FFMPEG_HINTS} PATH_SUFFIXES lib bin REQUIRED)
    find_library(FFMPEG_AVUTIL_LIB NAMES avutil libavutil HINTS ${_FFMPEG_HINTS} PATH_SUFFIXES lib bin REQUIRED)
    find_library(FFMPEG_SWSCALE_LIB NAMES swscale libswscale HINTS ${_FFMPEG_HINTS} PATH_SUFFIXES lib bin REQUIRED)
    find_library(FFMPEG_SWRESAMPLE_LIB NAMES swresample libswresample HINTS ${_FFMPEG_HINTS} PATH_SUFFIXES lib bin REQUIRED)

    add_library(PurrMo_FFmpeg INTERFACE)
    target_include_directories(PurrMo_FFmpeg INTERFACE "${FFMPEG_INCLUDE_DIR}")
    target_link_libraries(PurrMo_FFmpeg INTERFACE
        "${FFMPEG_AVFORMAT_LIB}"
        "${FFMPEG_AVCODEC_LIB}"
        "${FFMPEG_AVUTIL_LIB}"
        "${FFMPEG_SWSCALE_LIB}"
        "${FFMPEG_SWRESAMPLE_LIB}"
    )

    find_package(unofficial-sqlite3 CONFIG QUIET)
    if(TARGET unofficial::sqlite3::sqlite3)
        add_library(PurrMo_SQLite3 INTERFACE)
        target_link_libraries(PurrMo_SQLite3 INTERFACE unofficial::sqlite3::sqlite3)
    else()
        find_path(SQLITE3_INCLUDE_DIR NAMES sqlite3.h PATH_SUFFIXES include REQUIRED)
        find_library(SQLITE3_LIBRARY NAMES sqlite3 libsqlite3 sqlite3_static PATH_SUFFIXES lib bin REQUIRED)
        add_library(PurrMo_SQLite3 INTERFACE)
        target_include_directories(PurrMo_SQLite3 INTERFACE "${SQLITE3_INCLUDE_DIR}")
        target_link_libraries(PurrMo_SQLite3 INTERFACE "${SQLITE3_LIBRARY}")
    endif()
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
        libavformat
        libavcodec
        libavutil
        libswscale
        libswresample
    )
    pkg_check_modules(SQLITE3 REQUIRED IMPORTED_TARGET sqlite3)

    add_library(PurrMo_FFmpeg INTERFACE)
    target_link_libraries(PurrMo_FFmpeg INTERFACE PkgConfig::FFMPEG)

    add_library(PurrMo_SQLite3 INTERFACE)
    target_link_libraries(PurrMo_SQLite3 INTERFACE PkgConfig::SQLITE3)
endif()

set(PURRMO_CORE_SOURCES
    src/models/purrmo_types.h
    src/models/output_resolution_helper.h
    src/models/output_resolution_helper.cpp
    src/models/frame_rate_scheduler.h
    src/models/frame_rate_scheduler.cpp
    src/models/render_progress_tracker.h
    src/models/render_progress_tracker.cpp
    src/models/render_queue_operations.h
    src/engine/video_warp_engine.h
    src/engine/video_warp_factory.cpp
    src/engine/cuda_optical_flow.cuh
    src/engine/cuda_dis_raw.h
    src/engine/gl_compute_warp_engine.h
    src/engine/gl_compute_warp_engine.cpp
    src/engine/cpu_optical_flow_engine.h
    src/engine/cpu_optical_flow_engine.cpp
    src/engine/device_hardware_inspector.h
    src/engine/device_hardware_inspector.cpp
    src/engine/sample_cat_clip_generator.h
    src/engine/sample_cat_clip_generator.cpp
    src/engine/media_export_helper.h
    src/engine/media_export_helper.cpp
    src/engine/slowmo_video_processor.h
    src/engine/slowmo_video_processor.cpp
    src/data/clip_repository.h
    src/data/clip_repository.cpp
    src/service/platform_notifications.h
    src/service/platform_notifications.cpp
    src/service/portal_file_picker.h
    src/service/portal_file_picker.cpp
    src/service/render_controller.h
    src/service/render_controller.cpp
    src/viewmodel/purrmo_viewmodel.h
    src/viewmodel/purrmo_viewmodel.cpp
    src/ui/rounded_image_item.h
    src/ui/rounded_image_item.cpp
)

if(PURRMO_USE_CUDA)
    # Keep CUDA kernels isolated from Qt6 compile options/headers so MSVC+nvcc stays clean.
    add_library(purrmo_cuda STATIC
        src/engine/cuda_dis_raw.h
        src/engine/cuda_optical_flow.cu
    )
    target_include_directories(purrmo_cuda PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    if(WIN32)
        target_compile_definitions(purrmo_cuda PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
            _CRT_SECURE_NO_WARNINGS
            _ALLOW_COMPILER_AND_STL_VERSION_MISMATCH
        )
        if(MSVC)
            target_compile_options(purrmo_cuda PRIVATE
                $<$<COMPILE_LANGUAGE:CUDA>:-allow-unsupported-compiler>
                $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=/utf-8>
            )
        endif()
    endif()
    if(TARGET CUDA::cudart_static)
        target_link_libraries(purrmo_cuda PRIVATE CUDA::cudart_static)
    else()
        target_link_libraries(purrmo_cuda PRIVATE CUDA::cudart)
    endif()
    set_target_properties(purrmo_cuda PROPERTIES AUTOMOC OFF AUTORCC OFF)
    list(APPEND PURRMO_CORE_SOURCES src/engine/cuda_optical_flow_bridge.cpp)
endif()

add_library(purrmo_core STATIC ${PURRMO_CORE_SOURCES})

target_include_directories(purrmo_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(purrmo_core PUBLIC
    PURRMO_HAS_CUDA=$<BOOL:${PURRMO_USE_CUDA}>
    PURRMO_HAS_DBUS=$<BOOL:${PURRMO_USE_DBUS}>
)

if(WIN32)
    target_compile_definitions(purrmo_core PUBLIC
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        _CRT_SECURE_NO_WARNINGS
    )
    if(MSVC)
        target_compile_options(purrmo_core PUBLIC
            $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
            $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:RelWithDebInfo>>:/Z7>
        )
    endif()
endif()

target_link_libraries(purrmo_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::OpenGL
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Multimedia
    PurrMo_FFmpeg
    PurrMo_SQLite3
)

if(PURRMO_USE_DBUS)
    target_link_libraries(purrmo_core PUBLIC Qt6::DBus)
endif()

if(WIN32)
    target_link_libraries(purrmo_core PUBLIC
        shell32
        ole32
        advapi32
        user32
    )
endif()

if(TARGET Qt6::QuickShapes)
    target_link_libraries(purrmo_core PUBLIC Qt6::QuickShapes)
endif()

if(PURRMO_USE_CUDA)
    target_link_libraries(purrmo_core PUBLIC purrmo_cuda)
    if(TARGET CUDA::cudart_static)
        target_link_libraries(purrmo_core PUBLIC CUDA::cudart_static)
    else()
        target_link_libraries(purrmo_core PUBLIC CUDA::cudart)
    endif()
    message(STATUS "PurrMo: NVIDIA CUDA acceleration ENABLED (arch=${CMAKE_CUDA_ARCHITECTURES}) + OpenGL Compute + CPU DIS")
else()
    message(STATUS "PurrMo: Universal OpenGL 4.3 Compute + Hardware Encoders (NVENC/AMF/QSV) + CPU DIS edition (PURRMO_HAS_CUDA=0)")
endif()

if(WIN32)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/purrmo.ico" PURRMO_ICO_PATH)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/src/windows/purrmo.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/purrmo.rc"
        @ONLY
    )
    add_executable(purrmo WIN32
        src/main.cpp
        src/resources.qrc
        "${CMAKE_CURRENT_BINARY_DIR}/purrmo.rc"
    )
else()
    add_executable(purrmo
        src/main.cpp
        src/resources.qrc
    )
endif()
target_link_libraries(purrmo PRIVATE purrmo_core)

if(PURRMO_BUILD_TESTS AND TARGET Qt6::Test)
    add_executable(purrmo_tests
        tests/purrmo_tests.cpp
        src/resources.qrc
    )
    target_link_libraries(purrmo_tests PRIVATE
        purrmo_core
        Qt6::Test
    )
endif()

if(WIN32)
    install(TARGETS purrmo
        RUNTIME DESTINATION .
    )
    install(FILES LICENSE README.md
        DESTINATION .
    )
else()
    install(TARGETS purrmo
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
    install(FILES assets/purrmo.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    )
    install(FILES LICENSE
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/purrmo
    )
endif()
