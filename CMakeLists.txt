cmake_minimum_required(VERSION 3.12)
project(alex)

set(CMAKE_CXX_STANDARD 14)

# Define the macro ‘DEBUG' in the debug mode
if(CMAKE_BUILD_TYPE STREQUAL Debug)
    ADD_DEFINITIONS(-DDEBUG)
endif()

if(MSVC)
    set(CMAKE_CXX_FLAGS "/O2 /arch:AVX2 /W1 /EHsc")
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Intel")
    set(CMAKE_CXX_FLAGS "-O3 -xHost")
else()
    # clang and gcc
    set(CMAKE_CXX_FLAGS "-O3 -march=native -Wall -Wextra")
endif()

include_directories(src/core)

find_path(UPMEM_INCLUDE_DIR dpu.h REQUIRED)
find_library(UPMEM_LIB dpu REQUIRED)
find_program(UPMEM_DPU_COMPILER NAMES dpu-upmem-dpurte-clang dpu-clang REQUIRED)

add_library(pim_host
    src/pim/host/HostOverflowMap.cpp
    src/pim/host/DpuRequestQueue.cpp
    src/pim/host/PimAlexIndex.cpp
)
target_include_directories(pim_host PUBLIC src PRIVATE ${UPMEM_INCLUDE_DIR})
target_link_libraries(pim_host PRIVATE ${UPMEM_LIB})

add_executable(example src/examples/main.cpp)
add_executable(benchmark src/benchmark/main.cpp)
add_executable(pim_cli tools/pim_cli.cpp)
target_link_libraries(pim_cli PRIVATE pim_host)

set(DOCTEST_DOWNLOAD_DIR ${CMAKE_CURRENT_BINARY_DIR}/doctest)
file(MAKE_DIRECTORY ${DOCTEST_DOWNLOAD_DIR})
file(DOWNLOAD
    https://raw.githubusercontent.com/onqtam/doctest/2.4.6/doctest/doctest.h
    ${DOCTEST_DOWNLOAD_DIR}/doctest.h
    STATUS DOCTEST_DOWNLOAD_STATUS
)
list(GET DOCTEST_DOWNLOAD_STATUS 0 DOCTEST_DOWNLOAD_STATUS_CODE)

if(DOCTEST_DOWNLOAD_STATUS_CODE EQUAL 0)
    add_executable(test_alex test/unittest_main.cpp)
    target_include_directories(test_alex PRIVATE ${DOCTEST_DOWNLOAD_DIR})
    target_link_libraries(test_alex PRIVATE pim_host)

    enable_testing()
    add_test(test_alex test_alex)
endif()

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/pim_dpu_kernel
    COMMAND ${UPMEM_DPU_COMPILER} -O2 -o ${CMAKE_CURRENT_BINARY_DIR}/pim_dpu_kernel
            ${CMAKE_CURRENT_SOURCE_DIR}/src/pim/dpu/task.c
            -I${CMAKE_CURRENT_SOURCE_DIR}/src/pim/shared
            -I${CMAKE_CURRENT_SOURCE_DIR}/src/pim/dpu
    DEPENDS
            src/pim/dpu/task.c
            src/pim/shared/protocol.h
    VERBATIM
)
add_custom_target(pim_dpu_kernel ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/pim_dpu_kernel)
