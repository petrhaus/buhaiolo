cmake_minimum_required(VERSION 3.20)
project(Buhaiolo VERSION 0.1.0 LANGUAGES CXX)

# Il runtime va compilato per la destinazione del programma, che può differire da quella di Buhaiolo.
set(runtime "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${runtime}")
file(READ "${runtime}" bytes HEX)
string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/runtime.inc" CONTENT "${bytes}\n")

add_executable(buhaiolo
    src/main.cpp
    src/platform.cpp
    src/lexer.cpp
    src/parser.cpp
    src/llvm.cpp
)

set_target_properties(buhaiolo PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)
target_include_directories(buhaiolo PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

if(MSVC)
    target_compile_options(buhaiolo PRIVATE /utf-8 /W4 /permissive-)
    target_compile_definitions(buhaiolo PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(buhaiolo PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MINGW)
    target_link_options(buhaiolo PRIVATE -municode)
endif()

install(TARGETS buhaiolo RUNTIME DESTINATION bin)
install(FILES src/runtime.c DESTINATION share/buhaiolo)
install(DIRECTORY skills/ DESTINATION skills COMPONENT skills EXCLUDE_FROM_ALL)

add_custom_target(demo
    COMMAND buhaiolo --gnamo "${CMAKE_CURRENT_SOURCE_DIR}/esempi/cantucci.buh"
    DEPENDS buhaiolo
    VERBATIM
)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 3.8 COMPONENTS Interpreter REQUIRED)
    add_test(
        NAME buhaiolo
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test.py" "$<TARGET_FILE:buhaiolo>"
    )
endif()
