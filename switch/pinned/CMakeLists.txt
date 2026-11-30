cmake_minimum_required(VERSION 3.25)
project(pdz_nx_pinned LANGUAGES C CXX)
if(NOT NINTENDO_SWITCH OR NOT CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
    message(FATAL_ERROR "Use devkitPro Switch.cmake")
endif()
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(REX_EXCEPTION_SOURCE "" CACHE PATH "Reference SDK with selected BSD Horizon patches")
if(NOT EXISTS "${REX_EXCEPTION_SOURCE}/src/core/switch_exception_probe.h")
    message(FATAL_ERROR "Run prepare-reference.sh before configuring")
endif()
add_executable(pdz_nx_pinned main.cpp
    "${REX_EXCEPTION_SOURCE}/src/core/guest_memory_switch.cpp"
    "${REX_EXCEPTION_SOURCE}/src/core/exception_handler_switch.cpp"
    "${REX_EXCEPTION_SOURCE}/src/core/exception_handler.cpp")
target_include_directories(pdz_nx_pinned PRIVATE "${REX_EXCEPTION_SOURCE}/include" "${REX_EXCEPTION_SOURCE}/src/core")
target_compile_options(pdz_nx_pinned PRIVATE -Wall -Wextra -fno-strict-aliasing -ffp-model=strict -fno-omit-frame-pointer)
nx_create_nro(pdz_nx_pinned)
