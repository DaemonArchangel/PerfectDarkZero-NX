# Clang frontend + devkitA64 GCC linker/specs; based on the documented
# Project8 Switch toolchain approach. Keep host tools separate from target code.
set(DEVKITPRO "$ENV{DEVKITPRO}" CACHE PATH "devkitPro")
if(NOT DEVKITPRO)
    set(DEVKITPRO /opt/devkitpro CACHE PATH "devkitPro" FORCE)
endif()
set(CMAKE_C_COMPILER clang-19 CACHE FILEPATH "Clang C")
set(CMAKE_CXX_COMPILER clang++-19 CACHE FILEPATH "Clang C++")
set(CMAKE_C_COMPILER_TARGET aarch64-none-elf)
set(CMAKE_CXX_COMPILER_TARGET aarch64-none-elf)
set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_CURRENT_LIST_DIR}/clang-rules.cmake")
include("${DEVKITPRO}/cmake/Switch.cmake")
set(CMAKE_SYSROOT "${DEVKITPRO}/devkitA64/aarch64-none-elf")
execute_process(COMMAND "${DEVKITPRO}/devkitA64/bin/aarch64-none-elf-g++" -dumpversion
    OUTPUT_VARIABLE PDZ_GCC_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
