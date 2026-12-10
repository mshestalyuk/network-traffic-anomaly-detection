cmake_minimum_required(VERSION 3.24)
project(traffic_change_detection LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(tcd_common STATIC
  src/cli/cli.cpp
  src/common/io.cpp
  src/common/detector.cpp
  src/common/report.cpp
)
target_include_directories(tcd_common PUBLIC include)
target_compile_options(tcd_common PRIVATE -Wall -Wextra)

add_executable(tcd_seq src/seq/main.cpp)
target_link_libraries(tcd_seq PRIVATE tcd_common)

if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND NOT OpenMP_CXX_FLAGS)
  execute_process(COMMAND brew --prefix libomp
                  OUTPUT_VARIABLE LIBOMP_PREFIX OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  if(NOT EXISTS "${LIBOMP_PREFIX}/lib/libomp.dylib")
    set(LIBOMP_PREFIX "")
    foreach(dir /opt/homebrew/opt/libomp /usr/local/opt/libomp)
      if(EXISTS ${dir}/lib/libomp.dylib)
        set(LIBOMP_PREFIX ${dir})
      endif()
    endforeach()
  endif()
  if(LIBOMP_PREFIX)
    set(OpenMP_CXX_FLAGS "-Xclang -fopenmp -I${LIBOMP_PREFIX}/include")
    set(OpenMP_CXX_LIB_NAMES omp)
    set(OpenMP_omp_LIBRARY ${LIBOMP_PREFIX}/lib/libomp.dylib)
  else()
    message(WARNING "libomp not found, run: brew install libomp")
  endif()
endif()

find_package(OpenMP)
if(OpenMP_CXX_FOUND)
  add_executable(tcd_omp src/omp/main.cpp)
  target_link_libraries(tcd_omp PRIVATE tcd_common OpenMP::OpenMP_CXX)
endif()

find_package(MPI COMPONENTS CXX)
if(MPI_CXX_FOUND)
  add_executable(tcd_mpi src/mpi/main.cpp)
  target_link_libraries(tcd_mpi PRIVATE tcd_common MPI::MPI_CXX)
  if(OpenMP_CXX_FOUND)
    target_link_libraries(tcd_mpi PRIVATE OpenMP::OpenMP_CXX)
  endif()
endif()
