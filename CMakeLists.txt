cmake_minimum_required(VERSION 3.24)
project(traffic_change_detection LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(TCD_WITH_OPENMP "Build the OpenMP version"              ON)
option(TCD_WITH_MPI    "Build the MPI version"                 ON)
option(TCD_WITH_CUDA   "Build the CUDA version (if nvcc found)" ON)

# ---------------------------------------------------------------- common ---
add_library(tcd_common STATIC
  src/common/io.cpp
  src/common/cli.cpp
  src/common/detector.cpp
  src/common/report.cpp
)
target_include_directories(tcd_common PUBLIC include)
target_compile_options(tcd_common PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra>)

# ------------------------------------------------------------ sequential ---
# Reference implementation: every parallel version must reproduce its output.
add_executable(tcd_seq src/seq/main.cpp)
target_link_libraries(tcd_seq PRIVATE tcd_common)

# ---------------------------------------------------------------- OpenMP ---
find_package(OpenMP)
if(TCD_WITH_OPENMP AND OpenMP_CXX_FOUND)
  add_executable(tcd_omp src/omp/main.cpp)
  target_link_libraries(tcd_omp PRIVATE tcd_common OpenMP::OpenMP_CXX)
else()
  message(STATUS "OpenMP not found/disabled - skipping tcd_omp")
endif()

# ------------------------------------------------------------------- MPI ---
find_package(MPI COMPONENTS CXX)
if(TCD_WITH_MPI AND MPI_CXX_FOUND)
  add_executable(tcd_mpi src/mpi/main.cpp)
  target_link_libraries(tcd_mpi PRIVATE tcd_common MPI::MPI_CXX)
  if(OpenMP_CXX_FOUND)          # optional hybrid MPI+OpenMP inside each rank
    target_link_libraries(tcd_mpi PRIVATE OpenMP::OpenMP_CXX)
  endif()
else()
  message(STATUS "MPI not found/disabled - skipping tcd_mpi")
endif()

# ------------------------------------------------------------------ CUDA ---
if(TCD_WITH_CUDA)
  include(CheckLanguage)
  check_language(CUDA)
  if(CMAKE_CUDA_COMPILER)
    enable_language(CUDA)
    set(CMAKE_CUDA_STANDARD 17)
    if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
      set(CMAKE_CUDA_ARCHITECTURES native)
    endif()
    add_executable(tcd_cuda src/cuda/main.cu)
    target_link_libraries(tcd_cuda PRIVATE tcd_common)
  else()
    message(STATUS "nvcc not found - skipping tcd_cuda")
  endif()
endif()
