add_subdirectory(Parse)

add_executable(cc1_record_tests AST/RecordTests.cpp)
target_compile_definitions(cc1_record_tests PRIVATE
  CC1_RECORD_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/AST/fixtures/records")
target_link_libraries(cc1_record_tests PRIVATE
  cc1_parse cc1_sema cc1_project_options cc1_warnings)
add_test(NAME ast_records COMMAND cc1_record_tests)

add_executable(cc1_conversion_warning_tests Sema/ConversionWarningTests.cpp)
target_compile_definitions(cc1_conversion_warning_tests PRIVATE
  CC1_CONVERSION_WARNING_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Sema/fixtures/conversions")
target_link_libraries(cc1_conversion_warning_tests PRIVATE
  cc1_parse cc1_sema cc1_project_options cc1_warnings)
add_test(NAME sema_conversion_warnings COMMAND cc1_conversion_warning_tests)

add_test(NAME conversion_warnings_cli
  COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1>
    -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/Sema/fixtures/conversions
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckConversionWarnings.cmake)

add_executable(cc1_init_list_tests Sema/InitListTests.cpp)
target_compile_definitions(cc1_init_list_tests PRIVATE
  CC1_INIT_LIST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/CodeGen/Initializers")
target_link_libraries(cc1_init_list_tests PRIVATE
  cc1_parse cc1_sema cc1_project_options cc1_warnings)
add_test(NAME initializer_frontend COMMAND cc1_init_list_tests)

add_test(NAME sema_variadic
  COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1>
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CodeGen/Variadic/CheckSema.cmake)

add_executable(cc1_ast_tests AST/ASTContextTests.cpp)
target_link_libraries(cc1_ast_tests
  PRIVATE cc1_parse cc1_sema cc1_project_options cc1_warnings
)
add_test(NAME ast_context COMMAND cc1_ast_tests)

add_executable(cc1_constant_expr_tests AST/ConstantExprTests.cpp)
target_link_libraries(cc1_constant_expr_tests PRIVATE
  cc1_ast cc1_project_options cc1_warnings)
add_test(NAME ast_constant_expr COMMAND cc1_constant_expr_tests)

add_executable(cc1_address_constant_tests AST/AddressConstantTests.cpp)
target_compile_definitions(cc1_address_constant_tests PRIVATE
  CC1_ADDRESS_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/AST/fixtures/address_constants")
target_link_libraries(cc1_address_constant_tests PRIVATE
  cc1_parse cc1_sema cc1_project_options cc1_warnings)
add_test(NAME ast_address_constant COMMAND cc1_address_constant_tests)

add_executable(cc1_string_array_sema_tests Sema/StringArrayTests.cpp)
target_compile_definitions(cc1_string_array_sema_tests PRIVATE
  CC1_STRING_ARRAY_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/CodeGen/Literals")
target_link_libraries(cc1_string_array_sema_tests PRIVATE
  cc1_parse cc1_sema cc1_project_options cc1_warnings)
add_test(NAME sema_string_arrays COMMAND cc1_string_array_sema_tests)

add_executable(cc1_literal_lexer_tests Lex/LiteralTests.cpp)
target_compile_definitions(cc1_literal_lexer_tests PRIVATE
  CC1_LITERAL_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/CodeGen/Literals")
target_link_libraries(cc1_literal_lexer_tests PRIVATE
  cc1_lex cc1_project_options cc1_warnings)
add_test(NAME literal_lexer COMMAND cc1_literal_lexer_tests)

add_executable(cc1_frontend_tests Frontend/FrontendTests.cpp)
target_compile_definitions(cc1_frontend_tests
  PRIVATE CC1_TEST_SOURCE_DIR="${PROJECT_SOURCE_DIR}/Tests"
)
target_link_libraries(cc1_frontend_tests
  PRIVATE cc1_frontend cc1_project_options cc1_warnings
)
add_test(NAME frontend COMMAND cc1_frontend_tests)

add_executable(cc1_preprocessor_tests Lex/PreprocessorTests.cpp)
target_compile_definitions(cc1_preprocessor_tests
  PRIVATE CC1_TEST_SOURCE_DIR="${PROJECT_SOURCE_DIR}/Tests"
)
target_link_libraries(cc1_preprocessor_tests
  PRIVATE cc1_lex cc1_project_options cc1_warnings
)
add_test(NAME preprocessor COMMAND cc1_preprocessor_tests)
set_tests_properties(preprocessor PROPERTIES TIMEOUT 10)

add_test(NAME preprocessor_cli
  COMMAND ${CMAKE_COMMAND}
    -DCC1=$<TARGET_FILE:cc1>
    -DTEST_DIR=${CMAKE_CURRENT_SOURCE_DIR}/preprocessor
    -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/preprocessor-cli
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckPreprocessorCLI.cmake
)
set_tests_properties(preprocessor_cli PROPERTIES TIMEOUT 10)

if(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
  foreach(header IN ITEMS stddef stdint stdbool limits assert stdio stdlib string all)
    add_test(NAME system_headers_${header}
      COMMAND cc1 -fsyntax-only
        "${CMAKE_CURRENT_SOURCE_DIR}/Frontend/SystemHeaders/${header}.c")
  endforeach()
endif()

# Optional differential coverage; normal tests do not require Clang or Python.
find_program(CC1_REFERENCE_CLANG NAMES clang)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(CC1_REFERENCE_CLANG AND Python3_Interpreter_FOUND)
  add_test(NAME preprocessor_clang_comparison
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/CompareMacroExpansion.py
      --cc1 $<TARGET_FILE:cc1>
      --clang ${CC1_REFERENCE_CLANG}
      --scratch ${CMAKE_CURRENT_BINARY_DIR}/macro-comparison
  )
  set_tests_properties(preprocessor_clang_comparison PROPERTIES TIMEOUT 20)
endif()

add_executable(cc1_diagnostic_tests Basic/DiagnosticTests.cpp)
target_link_libraries(cc1_diagnostic_tests
  PRIVATE cc1_lex cc1_project_options cc1_warnings
)
add_test(NAME diagnostics COMMAND cc1_diagnostic_tests)

add_test(NAME diagnostics_cli
  COMMAND ${CMAKE_COMMAND}
    -DCC1=$<TARGET_FILE:cc1>
    -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/invalid_character.c
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckDiagnostics.cmake
)
set_tests_properties(diagnostics_cli PROPERTIES TIMEOUT 5)

foreach(FIXTURE IN ITEMS function_body empty_function_body void_return
                         nested_blocks expression_statements prototype_and_definition
                         basic_decls function_pointer)
  add_test(NAME cli_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/${FIXTURE}.c
      -DEXPECTED_STATUS=0
      -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckParserCLI.cmake
  )
  set_tests_properties(cli_${FIXTURE} PROPERTIES TIMEOUT 5)
endforeach()

foreach(FIXTURE IN ITEMS function_body basic_decls function_pointer
                         empty_function_body expression_statements nested_blocks
                         prototype_and_definition void_return ast_grouping ast_assignments
                         ast_unary ast_conditional ast_calls ast_comma_argument ast_index
                         ast_member ast_sizeof ast_literals mixed_structs
                         ast_escaped_literals ast_sizeof_expr ast_member_dot ast_unary_ops
                         preprocessor/program preprocessor/macros)
  add_test(NAME cli_ast_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/${FIXTURE}.c
      -DEXPECTED_STATUS=0
      -DDUMP_AST=ON
      -DEXPECTED_AST=${CMAKE_CURRENT_SOURCE_DIR}/${FIXTURE}.ast
      -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckParserCLI.cmake
  )
  set_tests_properties(cli_ast_${FIXTURE} PROPERTIES TIMEOUT 5)
endforeach()

function(cc1_add_cli_error_test fixture line col message)
  add_test(NAME cli_${fixture}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/${fixture}.c
      -DEXPECTED_STATUS=1
      "-DEXPECTED_DIAGNOSTIC=${line}:${col}: error: ${message}"
      -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckParserCLI.cmake
  )
  set_tests_properties(cli_${fixture} PROPERTIES TIMEOUT 5)
endfunction()

cc1_add_cli_error_test(invalid_missing_semicolon 3 1 "expected ';' after return")
cc1_add_cli_error_test(invalid_unclosed_block 3 1 "expected '}' at end of block")
cc1_add_cli_error_test(invalid_return_expression 2 14 "expected expression")
cc1_add_cli_error_test(invalid_ternary 2 14 "expected expression")
cc1_add_cli_error_test(invalid_parameter_list 1 12 "expected parameter type")

add_test(NAME cli_ast_invalid_parameter_list
  COMMAND ${CMAKE_COMMAND}
    -DCC1=$<TARGET_FILE:cc1>
    -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid_parameter_list.c
    -DEXPECTED_STATUS=1
    -DDUMP_AST=ON
    "-DEXPECTED_DIAGNOSTIC=1:12: error: expected parameter type"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckParserCLI.cmake
)
set_tests_properties(cli_ast_invalid_parameter_list PROPERTIES TIMEOUT 5)

add_custom_target(ast_audit
  COMMAND ${CMAKE_COMMAND}
    -DCC1=$<TARGET_FILE:cc1>
    -DOUTPUT_DIR=${PROJECT_BINARY_DIR}/ast-audit
    -P ${CMAKE_CURRENT_SOURCE_DIR}/AuditAST.cmake
  DEPENDS cc1
  COMMENT "Dumping all C fixtures and recording ASTs, diagnostics and exit statuses"
)

add_test(NAME cli_dump_tokens
  COMMAND ${CMAKE_COMMAND}
    -DCC1=$<TARGET_FILE:cc1>
    -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid_missing_semicolon.c
    -DEXPECTED_STATUS=0
    -DDUMP_TOKENS=ON
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckParserCLI.cmake
)
set_tests_properties(cli_dump_tokens PROPERTIES TIMEOUT 5)

add_executable(cc1_sema_tests Sema/SemaTests.cpp)
target_link_libraries(cc1_sema_tests
  PRIVATE cc1_parse cc1_sema cc1_project_options cc1_warnings
)
add_test(NAME sema COMMAND cc1_sema_tests)
set_tests_properties(sema PROPERTIES TIMEOUT 10)

add_test(NAME sema_cli
  COMMAND ${CMAKE_COMMAND}
    -DCC1=$<TARGET_FILE:cc1>
    -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/sema-cli
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckSemaCLI.cmake
)
set_tests_properties(sema_cli PROPERTIES TIMEOUT 10)

add_test(NAME mlir_cli
  COMMAND ${CMAKE_COMMAND}
    -DCC1=$<TARGET_FILE:cc1>
    -DMLIR_ENABLED=${CC1_ENABLE_MLIR}
    -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/mlir-cli
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckMLIRCLI.cmake
)
set_tests_properties(mlir_cli PROPERTIES TIMEOUT 10)

if(CC1_ENABLE_MLIR)
  add_subdirectory(Dialect/Tensorium)
  add_subdirectory(Conversion)
  if(CC1_ENABLE_MOPT)
    add_subdirectory(MOpt)
  endif()

  add_executable(cc1_mlir_tests CodeGen/MLIRGenTests.cpp)
  target_compile_definitions(cc1_mlir_tests
    PRIVATE CC1_TEST_SOURCE_DIR="${PROJECT_SOURCE_DIR}/Tests"
  )
  target_link_libraries(cc1_mlir_tests
    PRIVATE cc1_codegen cc1_parse cc1_sema cc1_project_options cc1_warnings
  )
  add_test(NAME mlir_codegen COMMAND cc1_mlir_tests)
  set_tests_properties(mlir_codegen PROPERTIES TIMEOUT 10)

  # Run the generated loop as native code when the LLVM tools are installed.
  # Use the tools exported by the selected MLIR package. PATH can still contain
  # an older installation when multiple LLVM versions coexist.
  if(TARGET mlir-opt AND TARGET mlir-translate)
    set(CC1_MLIR_OPT "$<TARGET_FILE:mlir-opt>")
    set(CC1_MLIR_TRANSLATE "$<TARGET_FILE:mlir-translate>")
  else()
    find_program(CC1_MLIR_OPT NAMES mlir-opt HINTS ${LLVM_TOOLS_BINARY_DIR})
    find_program(CC1_MLIR_TRANSLATE NAMES mlir-translate
      HINTS ${LLVM_TOOLS_BINARY_DIR})
  endif()
  find_program(CC1_RUNTIME_CLANG NAMES clang HINTS ${LLVM_TOOLS_BINARY_DIR})
  if(LLVM_VERSION_MAJOR GREATER_EQUAL 24)
    find_program(CC1_LLVM_AS NAMES llvm-as HINTS "${LLVM_TOOLS_BINARY_DIR}"
      NO_DEFAULT_PATH)
  endif()
  if(CC1_MLIR_OPT AND CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    add_test(NAME mlir_for_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1>
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_OPT=${CC1_MLIR_OPT}
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE}
        -DCLANG=${CC1_RUNTIME_CLANG}
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/For_stmt.c
        -DRUNNER=${CMAKE_CURRENT_SOURCE_DIR}/CodeGen/ForRuntime.c
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/mlir-for-runtime
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckMLIRForRuntime.cmake
    )
    set_tests_properties(mlir_for_runtime PROPERTIES TIMEOUT 30)

    add_test(NAME tensorium_memory_runtime
      COMMAND ${CMAKE_COMMAND}
        -DINPUT_IS_MLIR=ON
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_OPT=${CC1_MLIR_OPT}
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE}
        -DCLANG=${CC1_RUNTIME_CLANG}
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/Conversion/scalar_memory.mlir
        -DRUNNER=${CMAKE_CURRENT_SOURCE_DIR}/Conversion/ScalarMemoryRuntime.c
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/tensorium-memory-runtime
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckMLIRForRuntime.cmake
    )
    set_tests_properties(tensorium_memory_runtime PROPERTIES TIMEOUT 30)
  endif()

  add_subdirectory(CodeGen/Memory)
  add_subdirectory(CodeGen/SSA)
  add_subdirectory(CodeGen/Globals)
  add_subdirectory(CodeGen/Operators)
  add_subdirectory(CodeGen/Floating)
  add_subdirectory(CodeGen/Literals)
  add_subdirectory(CodeGen/Variadic)
  add_subdirectory(CodeGen/Initializers)
  add_subdirectory(Driver)
endif()
add_subdirectory(Enums)
add_subdirectory(Switch)
add_subdirectory(Pragmas)

function(add_codegen_analysis_test target source)
  add_executable(${target} ${source})
  target_compile_definitions(${target} PRIVATE
    CC1_TEST_SOURCE_DIR="${PROJECT_SOURCE_DIR}/Tests")
  target_link_libraries(${target} PRIVATE
    cc1_frontend cc1_project_options cc1_warnings)
  # With MLIR, cc1_frontend already links the analyses through cc1_codegen.
  if(NOT CC1_ENABLE_MLIR)
    target_link_libraries(${target} PRIVATE cc1_codegen_analysis)
  endif()
endfunction()

add_codegen_analysis_test(cc1_local_storage_tests CodeGen/LocalStorageAnalysisTests.cpp)
add_test(NAME local_storage_analysis COMMAND cc1_local_storage_tests)
set_tests_properties(local_storage_analysis PROPERTIES TIMEOUT 10)
add_subdirectory(CodeGen/Loops)
