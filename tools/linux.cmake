# Builds for Linux from any computer with zig (ext/tools/zig): 32-bit x86 with SSE2, C library 2.17 (2013) or newer
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)
find_program(ZIG zig REQUIRED HINTS ${CMAKE_CURRENT_LIST_DIR}/../ext/tools/zig/ziglang)
set(CMAKE_C_COMPILER ${ZIG} cc -target x86-linux-gnu.2.17)
find_program(CMAKE_AR llvm-ar REQUIRED)
find_program(CMAKE_RANLIB llvm-ranlib REQUIRED)
set(CMAKE_C_FLAGS_INIT "-mcpu=pentium4 -fno-sanitize=all")
