# Reference the actual shared sources; never copy or fork the algorithm.
get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
idf_component_register(
    SRCS "${PROJECT_ROOT}/src/domain.cpp"
         "${PROJECT_ROOT}/src/allocation_core/values.cpp"
         "${PROJECT_ROOT}/src/allocation_core/engine.cpp"
    INCLUDE_DIRS "${PROJECT_ROOT}/include")
set_target_properties(${COMPONENT_LIB} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
# Last standard option wins over IDF's component-wide default.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wpedantic -std=c++17)
if(NOT CONFIG_COMPILER_CXX_EXCEPTIONS)
    message(FATAL_ERROR "The unchanged shared sources require C++ exceptions")
endif()
