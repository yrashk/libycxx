# Downstream add_subdirectory consumer of ycxx::modules with native implementation modules
# (YCXX_MODULES=ON, YCXX_SOURCE_MODULES=AUTO, #54): exercises direct executable, intermediate
# static and object libraries, shared library, and module plugin targets with consumer-specific
# compile options that trigger CMake's synthetic BMI nodes (ycxx_modules@synth_*).
cmake_minimum_required(VERSION 3.28)
project(ycxx_test_embedded_modules LANGUAGES C CXX)

find_package(Threads REQUIRED)
add_subdirectory(${LIBYCXX_SOURCE_DIR} libycxx EXCLUDE_FROM_ALL)

# Direct executable linking ycxx::modules (uses parallel_scheduler to pull in parallel_scheduler.cppm.o
# and its std module initializer, exercising static archive rescan order).
add_executable(direct_app direct.cpp)
target_compile_definitions(direct_app PRIVATE LIBYCXX_EMBEDDED_CONSUMER=1)
target_link_libraries(direct_app PRIVATE ycxx::modules Threads::Threads)

# Intermediate static library importing std, consumed by an executable that does not link ycxx directly.
add_library(mid_static STATIC mid_static.cpp)
target_compile_definitions(mid_static PRIVATE LIBYCXX_EMBEDDED_CONSUMER=1)
target_link_libraries(mid_static PUBLIC ycxx::modules)
add_executable(via_static_app via_static.cpp)
target_link_libraries(via_static_app PRIVATE mid_static)

# Intermediate object library importing std, consumed by an executable.
add_library(mid_obj OBJECT mid_obj.cpp)
target_compile_definitions(mid_obj PRIVATE LIBYCXX_EMBEDDED_CONSUMER=1)
target_link_libraries(mid_obj PUBLIC ycxx::modules)
add_executable(via_obj_app via_obj.cpp)
target_link_libraries(via_obj_app PRIVATE mid_obj)

# Shared library and loadable module plugin linking ycxx::modules.
add_library(mid_shared SHARED mid_shared.cpp)
target_compile_definitions(mid_shared PRIVATE LIBYCXX_EMBEDDED_CONSUMER=1)
target_link_libraries(mid_shared PRIVATE ycxx::modules)
add_executable(via_shared_app via_shared.cpp)
target_link_libraries(via_shared_app PRIVATE ycxx::modules mid_shared)

add_library(mid_plugin MODULE mid_plugin.cpp)
target_compile_definitions(mid_plugin PRIVATE LIBYCXX_EMBEDDED_CONSUMER=1)
target_link_libraries(mid_plugin PRIVATE ycxx::modules)
