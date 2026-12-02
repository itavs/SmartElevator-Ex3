idf_component_register(SRCS "main.cpp" INCLUDE_DIRS "."
                       PRIV_REQUIRES allocation_core esp_system heap freertos log)
set_target_properties(${COMPONENT_LIB} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
# IDF appends its C++23 default after CMAKE_CXX_STANDARD; override it explicitly.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wpedantic -std=c++17)
