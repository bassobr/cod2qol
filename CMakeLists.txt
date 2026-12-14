cmake_minimum_required(VERSION 3.20)
project(cod2qol C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "cod2qol must be built as 32-bit (use cmake/toolchain-i686-mingw.cmake)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# --- MinHook (static) ---------------------------------------------------------
add_library(minhook STATIC
  third_party/minhook/src/buffer.c
  third_party/minhook/src/hook.c
  third_party/minhook/src/trampoline.c
  third_party/minhook/src/hde/hde32.c)
target_include_directories(minhook PUBLIC third_party/minhook/include)

# --- Proxy exports ------------------------------------------------------------
# exports.def is generated from the user's own mss32.dll by tools/gen_def.py
# (the original is renamed to mss32_orig.dll and every export is forwarded).
set(QOL_DEF ${CMAKE_SOURCE_DIR}/src/proxy/exports.def)
if(NOT EXISTS ${QOL_DEF})
  message(WARNING "src/proxy/exports.def missing - run tools/gen_def.py first. Building without forwarders.")
  set(QOL_DEF "")
endif()

file(GLOB_RECURSE QOL_SOURCES CONFIGURE_DEPENDS
  src/core/*.cpp src/render/*.cpp src/audio/*.cpp src/input/*.cpp src/proxy/*.cpp src/ui/*.cpp)

add_library(mss32 SHARED ${QOL_SOURCES} ${QOL_DEF})
set_target_properties(mss32 PROPERTIES PREFIX "" OUTPUT_NAME "mss32")
target_include_directories(mss32 PRIVATE src)
# the version shown in game and in the package name: one source, the VERSION file
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" QOL_VERSION_STRING LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
target_compile_definitions(mss32 PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0601
  QOL_VERSION="${QOL_VERSION_STRING}")
target_compile_options(mss32 PRIVATE -Wall -Wextra -Wno-unused-parameter -fno-exceptions)
target_link_options(mss32 PRIVATE -static -static-libgcc -static-libstdc++ -Wl,--enable-stdcall-fixup)
# SDL3 (static, input subsystems only) - built by tools/build_sdl.sh
set(SDL3_STATIC ${CMAKE_SOURCE_DIR}/build/ext/sdl/libSDL3.a)
if(NOT EXISTS ${SDL3_STATIC})
  message(FATAL_ERROR "SDL3 not built - run tools/build_sdl.sh")
endif()
target_include_directories(mss32 PRIVATE third_party/SDL/include)
target_link_libraries(mss32 PRIVATE minhook ${SDL3_STATIC} dbghelp winmm
  user32 gdi32 imm32 ole32 oleaut32 version uuid advapi32 setupapi shell32 cfgmgr32)
