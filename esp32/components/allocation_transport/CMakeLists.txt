get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
idf_component_register(
    SRCS "${PROJECT_ROOT}/src/transport/frame.cpp"
         "${PROJECT_ROOT}/src/transport/codec.cpp"
         "${PROJECT_ROOT}/src/transport/session.cpp"
         "${PROJECT_ROOT}/src/transport/tcp.cpp"
         "${PROJECT_ROOT}/src/transport/allocator_host.cpp"
         "${PROJECT_ROOT}/src/pc_adapters/config.cpp"
    INCLUDE_DIRS "${PROJECT_ROOT}/include"
    PRIV_INCLUDE_DIRS "${PROJECT_ROOT}/third_party/nlohmann_json"
    REQUIRES allocation_core lwip)
set_target_properties(${COMPONENT_LIB} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wpedantic -std=c++17)
