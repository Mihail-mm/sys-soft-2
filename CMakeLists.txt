cmake_minimum_required(VERSION 3.20)
project(spo_lab2 C)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(WIN32)
    set(FLEX wsl.exe -d Ubuntu -- flex)
    set(BISON wsl.exe -d Ubuntu -- bison)
else()
    find_program(FLEX flex REQUIRED)
    find_program(BISON bison REQUIRED)
endif()

configure_file(grammar/parser.y parser.y COPYONLY)
add_custom_command(OUTPUT generated.c generated.h
    COMMAND ${BISON} -Wall -Werror -d -o generated.c parser.y
    DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/parser.y"
    VERBATIM)

configure_file(grammar/lexer.l lexer.l COPYONLY)
add_custom_command(OUTPUT scanner.c scanner.h
    COMMAND ${FLEX} --header-file=scanner.h -o scanner.c lexer.l
    DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/lexer.l" generated.h
    VERBATIM)

add_library(lang STATIC generated.c generated.h scanner.c scanner.h
    src/lang/parser.c src/lang/ast.c src/lang/ast_builder.c src/lang/tree_writer.c)
target_include_directories(lang PUBLIC include PRIVATE src/lang "${CMAKE_CURRENT_BINARY_DIR}")

add_library(cfg STATIC src/cfg/analyzer.c src/cfg/cfg_builder.c
    src/cfg/operations.c src/cfg/call_graph.c src/cfg/dot_writer.c)
target_link_libraries(cfg PUBLIC lang)
add_executable(lab2 src/main.c)
target_link_libraries(lab2 PRIVATE cfg)

enable_testing()
add_executable(parser_tests tests/parser_tests.c)
target_link_libraries(parser_tests PRIVATE lang)
add_test(NAME parser COMMAND parser_tests)
add_executable(cfg_tests tests/cfg_tests.c)
target_link_libraries(cfg_tests PRIVATE cfg)
add_test(NAME cfg COMMAND cfg_tests)

set(examples "${CMAKE_CURRENT_SOURCE_DIR}/examples")
add_test(NAME files COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:lab2>"
    "-DEXAMPLES=${examples}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/files.cmake")
foreach(name example expressions)
    add_test(NAME ${name} COMMAND lab2 -o "graphs/${name}" "${examples}/${name}.txt")
endforeach()
add_test(NAME program COMMAND lab2 -o graphs/program "${examples}/program/main.txt"
    "${examples}/program/math.txt" "${examples}/program/util.txt")
add_test(NAME trees COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:lab2>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/trees.cmake")
