include("${DEVKITPRO}/cmake/dkp-rule-overrides.cmake")
set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES
    "${DEVKITPRO}/libnx/include"
    "${CMAKE_SYSROOT}/include/c++/${PDZ_GCC_VERSION}"
    "${CMAKE_SYSROOT}/include/c++/${PDZ_GCC_VERSION}/aarch64-none-elf"
    "${CMAKE_SYSROOT}/include/c++/${PDZ_GCC_VERSION}/backward")
foreach(lang C CXX)
    string(REPLACE "-mtp=soft" "-femulated-tls" CMAKE_${lang}_FLAGS_INIT "${CMAKE_${lang}_FLAGS_INIT}")
endforeach()
set(_flags "-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE")
set(CMAKE_C_LINK_EXECUTABLE "${DEVKITPRO}/devkitA64/bin/aarch64-none-elf-gcc ${_flags} <LINK_FLAGS> <OBJECTS> -o <TARGET> <LINK_LIBRARIES>")
set(CMAKE_CXX_LINK_EXECUTABLE "${DEVKITPRO}/devkitA64/bin/aarch64-none-elf-g++ ${_flags} <LINK_FLAGS> <OBJECTS> -o <TARGET> <LINK_LIBRARIES>")
