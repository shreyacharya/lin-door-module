include(${CMAKE_SOURCE_DIR}/cmake/host-warnings.cmake)

# Unity itself is third-party code: build it without our strict warning set.
add_library(unity STATIC ${CMAKE_SOURCE_DIR}/external/unity/src/unity.c)
target_include_directories(unity PUBLIC ${CMAKE_SOURCE_DIR}/external/unity/src)

# add_unity_test(<name> SOURCES <files...>)
# Builds one test executable from tests/<name>.c plus the given production sources
# and registers it with CTest.
function(add_unity_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
    add_executable(${name} ${CMAKE_CURRENT_SOURCE_DIR}/${name}.c ${ARG_SOURCES})
    target_include_directories(${name} PRIVATE ${PORTABLE_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}/fakes)
    target_compile_options(${name} PRIVATE ${HOST_WARNING_FLAGS})
    target_link_libraries(${name} PRIVATE unity)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_unity_test(test_lin_pid SOURCES ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_pid.c)
add_unity_test(test_lin_checksum SOURCES ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_checksum.c)
add_unity_test(test_lin_timing SOURCES ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_timing.c)
add_unity_test(test_lin_node SOURCES
    ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_node.c
    ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_pid.c
    ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_checksum.c
    ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_timing.c)
add_unity_test(test_lin_schedule SOURCES
    ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_schedule.c
    ${CMAKE_SOURCE_DIR}/app/src/lin_cluster.c)
add_unity_test(test_switch_node SOURCES ${CMAKE_SOURCE_DIR}/app/src/switch_node.c)
add_unity_test(test_door_ctrl SOURCES ${CMAKE_SOURCE_DIR}/app/src/door_ctrl.c)
add_unity_test(test_lin_power SOURCES ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_power.c)
add_unity_test(test_lin_tp SOURCES ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_tp.c)
add_unity_test(test_lin_diag SOURCES ${CMAKE_SOURCE_DIR}/app/src/lin_diag.c)
add_unity_test(test_diag_client SOURCES
    ${CMAKE_SOURCE_DIR}/app/src/diag_client.c
    ${CMAKE_SOURCE_DIR}/app/src/lin_diag.c
    ${CMAKE_SOURCE_DIR}/lin_stack/src/lin_tp.c)
