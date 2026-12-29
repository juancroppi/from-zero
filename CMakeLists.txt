cmake_minimum_required(VERSION 3.20)
project(FromZero VERSION 1.0.0 LANGUAGES C ASM_NASM RC)

if(NOT WIN32)
  message(FATAL_ERROR "FROM ZERO targets Windows.")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:C>:/W4> $<$<COMPILE_LANGUAGE:C>:/utf-8>)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wall> $<$<COMPILE_LANGUAGE:C>:-Wextra>)
  add_link_options(-static)
endif()

# ---- Core simulator library (no UI) ----
# The CPU, memory, hardware and execution engine are implemented in NASM.
# tools/gen_asm.c exports the layout of the C headers for them.
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/generated)
add_executable(gen_asm tools/gen_asm.c)
target_include_directories(gen_asm PRIVATE src)
set(Z8_LAYOUT ${CMAKE_BINARY_DIR}/generated/z8_layout.inc)
add_custom_command(OUTPUT ${Z8_LAYOUT}
  COMMAND gen_asm ${Z8_LAYOUT}
  DEPENDS gen_asm
  COMMENT "Generating assembly layout")
add_custom_target(z8_layout DEPENDS ${Z8_LAYOUT})
set(Z8_CORE_ASM
  asm/flags.asm
  asm/registers.asm
  asm/isa.asm
  asm/memory.asm
  asm/cpu.asm
  asm/execution.asm
  asm/io.asm
  asm/display.asm
  asm/keyboard.asm)
set_source_files_properties(${Z8_CORE_ASM} PROPERTIES OBJECT_DEPENDS
  "${Z8_LAYOUT};${CMAKE_SOURCE_DIR}/asm/core.inc;${CMAKE_SOURCE_DIR}/asm/common.inc")

add_library(zero8 STATIC
  asm/arithmetic.asm
  asm/bit_operations.asm
  asm/memory_operations.asm
  ${Z8_CORE_ASM}
  src/assembler/lexer.c
  src/assembler/parser.c
  src/assembler/assembler.c
  src/assembler/disassembler.c
  src/debugger/trace.c
  src/debugger/debugger.c
  src/project/project.c
  src/project/library.c
  src/project/challenge.c
  src/project/settings.c
  src/i18n/i18n.c
  src/i18n/es.c
)
target_compile_definitions(zero8 PUBLIC FZ_VERSION="${PROJECT_VERSION}")
target_include_directories(zero8 PUBLIC src)
target_link_libraries(zero8 PUBLIC shell32)
target_include_directories(zero8 PRIVATE asm ${CMAKE_BINARY_DIR}/generated)
add_dependencies(zero8 z8_layout)

file(GLOB Z8_EXAMPLES CONFIGURE_DEPENDS examples/*/*.z8asm examples/es/*/*.z8asm)
set(Z8_GEN ${CMAKE_BINARY_DIR}/generated/examples_data.c)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/generated)
add_custom_command(OUTPUT ${Z8_GEN}
  COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -DOUT=${Z8_GEN} -P ${CMAKE_SOURCE_DIR}/tools/embed.cmake
  DEPENDS ${Z8_EXAMPLES} tools/embed.cmake
  COMMENT "Embedding example programs")
target_sources(zero8 PRIVATE ${Z8_GEN})

# ---- Tests ----
enable_testing()
add_executable(zero8_tests
  tests/test_main.c tests/test_cpu.c tests/test_memory.c tests/test_instructions.c
  tests/test_assembler.c tests/test_execution.c tests/test_library.c tests/test_audit.c tests/test_release.c tests/test_i18n.c)
target_link_libraries(zero8_tests zero8)
foreach(t cpu memory instructions assembler execution examples audit release i18n)
  add_test(NAME ${t} COMMAND zero8_tests ${t})
endforeach()

add_executable(z8tool tools/z8tool.c)
target_link_libraries(z8tool zero8)

# ---- Application ----
add_executable(FromZero WIN32
  src/main.c
  src/platform/windows/win32_platform.c
  src/ui/renderer.c
  src/ui/ui.c
  src/ui/editor.c
  src/ui/application.c
  src/ui/main_window.c
  src/ui/panels/registers_panel.c
  src/ui/panels/terminal_panel.c
  src/ui/panels/memory_panel.c
  src/ui/panels/cpu_panel.c
  src/ui/panels/program_panel.c
  src/ui/panels/views_panel.c
  src/ui/panels/welcome.c)
target_link_libraries(FromZero zero8 gdi32 user32 comdlg32 shell32 ole32 dwmapi)
if(MSVC)
  target_link_options(FromZero PRIVATE /ENTRY:mainCRTStartup)
endif()
set_target_properties(FromZero PROPERTIES OUTPUT_NAME FromZero)

# ---- Headless UI tests ----
get_target_property(Z8_UI_SRC FromZero SOURCES)
list(REMOVE_ITEM Z8_UI_SRC src/main.c src/platform/windows/win32_platform.c)
add_executable(fromzero_ui_tests ${Z8_UI_SRC} tests/test_ui.c)
target_link_libraries(fromzero_ui_tests zero8 gdi32 user32 shell32 dwmapi)
add_test(NAME ui COMMAND fromzero_ui_tests)

# ---- Icon, manifest and version resources ----
function(fz_resources target desc)
  set(RC_NAME ${target})
  set(RC_DESC ${desc})
  set(rc ${CMAKE_BINARY_DIR}/generated/${target}.rc)
  configure_file(res/version.rc.in ${rc} @ONLY)
  set_source_files_properties(${rc} PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/res/fromzero.ico;${CMAKE_SOURCE_DIR}/res/fromzero.manifest")
  target_sources(${target} PRIVATE ${rc})
  if(MSVC)
    target_sources(${target} PRIVATE res/fromzero.manifest)
  endif()
endfunction()
fz_resources(FromZero "FROM ZERO - ZERO-8 computer laboratory")
fz_resources(z8tool "FROM ZERO command-line tool")
