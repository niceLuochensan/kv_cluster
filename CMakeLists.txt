CMAKE_MINIMUM_REQUIRED(VERSION 4.1)

project(kvCluster LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Werror)

include_directories(src/common)

add_library(hash_ring src/common/hash_ring.cc)

add_executable(test_ring_dump test/test_ring_dump.cc)
target_link_libraries(test_ring_dump hash_ring)

add_executable(kv_ring_dump app/ring_dump.cc)
target_link_libraries(kv_ring_dump hash_ring)

set_target_properties(test_ring_dump kv_ring_dump
  PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin"
)