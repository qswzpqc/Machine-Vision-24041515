# 机器视觉技术与应用 · 通用作业工程模板
# 用法：复制到任意作业文件夹（与 src/ images/ results/ 同级），一般不需要改
cmake_minimum_required(VERSION 3.16)
project(mv_task LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(MV_OPENCV_ROOT "D:/opencv/build")
if(NOT DEFINED OpenCV_DIR OR NOT EXISTS "${OpenCV_DIR}/OpenCVConfig.cmake")
  if(EXISTS "${MV_OPENCV_ROOT}/OpenCVConfig.cmake")
    set(OpenCV_DIR "${MV_OPENCV_ROOT}" CACHE PATH "OpenCV 的 build 目录")
  endif()
endif()

find_package(OpenCV QUIET)

# ------------------------------------------------------------------
# 兜底：OpenCV 4.6 的 OpenCVConfig.cmake 只识别到 MSVC 1930~1939（VS2022 17.0~17.9）。
# VS2022 17.10 以后 MSVC_VERSION 变成 194x，它没有对应分支，会把
# OpenCV_RUNTIME 留空，从而误报「没有兼容的二进制」。
# 这些 vc14/vc15 库与 VS2022 的 ABI 是兼容的，直接按路径链接即可。
# ------------------------------------------------------------------
if(NOT OpenCV_FOUND)
  set(OpenCV_INCLUDE_DIRS "${MV_OPENCV_ROOT}/include")
  foreach(_rt vc17 vc16 vc15 vc14)
    if(EXISTS "${MV_OPENCV_ROOT}/x64/${_rt}/lib/opencv_world460.lib")
      set(OpenCV_LIBS "${MV_OPENCV_ROOT}/x64/${_rt}/lib/opencv_world460.lib")
      set(OPENCV_RUNTIME_DIR "${MV_OPENCV_ROOT}/x64/${_rt}")
      message(STATUS "OpenCV: 走兜底直连 ${_rt}（VS2022 的 MSVC 版本不在 4.6 的兼容表里）")
      break()
    endif()
  endforeach()
else()
  message(STATUS "OpenCV: ${OpenCV_VERSION}  dir=${OpenCV_DIR}")
endif()

add_executable(main src/main.cpp)
target_include_directories(main PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(main PRIVATE ${OpenCV_LIBS})

if(MSVC)
  # 源码里写中文注释必须加 /utf-8，否则 MSVC 按 GBK 读会报 C2001
  target_compile_options(main PRIVATE /utf-8)
else()
  target_compile_options(main PRIVATE -Wall -Wextra)
endif()

# 把 opencv_world 的 dll 拷到 exe 旁边，免得运行时提示找不到 dll
if(NOT OPENCV_RUNTIME_DIR)
  set(OPENCV_RUNTIME_DIR "${MV_OPENCV_ROOT}/x64/vc15")
endif()
set(OPENCV_DLL "${OPENCV_RUNTIME_DIR}/bin/opencv_world460.dll")
if(EXISTS "${OPENCV_DLL}")
  add_custom_command(TARGET main POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${OPENCV_DLL}" $<TARGET_FILE_DIR:main>)
else()
  message(WARNING "没找到 ${OPENCV_DLL}，运行前请手动把 opencv_world460.dll 放到 exe 同目录")
endif()
