cmake_minimum_required(VERSION 3.16)
project(lumu_http_monitor CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_library(lumu_core STATIC
    src/ArgParser.cpp
    src/HostHistogram.cpp
)
target_include_directories(lumu_core PUBLIC src)

find_package(REQUIRED CONFIG)

option(LUMU_BUILD_MONITOR "Build the http_monitor executable (requires PcapPlusPlus via Conan)" ON)

if(LUMU_BUILD_MONITOR)
    find_package(PcapPlusPlus REQUIRED CONFIG)

    add_executable(http_monitor
        src/main.cpp
        src/HttpMonitor.cpp
    )
    target_link_libraries(http_monitor PRIVATE lumu_core PcapPlusPlus::PcapPlusPlus)
endif()
