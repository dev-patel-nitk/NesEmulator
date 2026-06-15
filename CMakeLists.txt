cmake_minimum_required(VERSION 3.20)
project(nesemu LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(NES_CORE_SOURCES
  src/bus.cpp
  src/cartridge.cpp
  src/cpu.cpp
  src/nes.cpp
  src/ppu.cpp
)

add_executable(nesemu
  ${NES_CORE_SOURCES}
  src/main.cpp
)

target_include_directories(nesemu PRIVATE src)

if(MSVC)
  target_compile_options(nesemu PRIVATE /W4)
else()
  target_compile_options(nesemu PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(APPLE)
  enable_language(OBJCXX)

  add_executable(nesplay
    ${NES_CORE_SOURCES}
    src/app_mac.mm
  )

  target_include_directories(nesplay PRIVATE src)
  target_link_libraries(nesplay PRIVATE
    "-framework Cocoa"
    "-framework QuartzCore"
  )
  target_compile_options(nesplay PRIVATE
    -Wall
    -Wextra
    -Wpedantic
  )
endif()
