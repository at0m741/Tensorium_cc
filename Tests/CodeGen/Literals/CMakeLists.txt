add_executable(cc1_literal_ir_tests LiteralIRTests.cpp)
target_compile_definitions(cc1_literal_ir_tests PRIVATE
  CC1_LITERAL_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cc1_literal_ir_tests PRIVATE
  cc1_codegen cc1_parse cc1_sema tensorium_to_llvm MLIRParser
  cc1_project_options cc1_warnings)
add_test(NAME mlir_literal_structure COMMAND cc1_literal_ir_tests)
set_tests_properties(mlir_literal_structure PROPERTIES TIMEOUT 10)

add_executable(cc1_global_string_ir_tests GlobalStringIRTests.cpp)
target_compile_definitions(cc1_global_string_ir_tests PRIVATE
  CC1_LITERAL_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cc1_global_string_ir_tests PRIVATE
  cc1_codegen cc1_parse cc1_sema tensorium_to_llvm MLIRParser
  cc1_project_options cc1_warnings)
add_test(NAME mlir_literal_global_structure COMMAND cc1_global_string_ir_tests)
set_tests_properties(mlir_literal_global_structure PROPERTIES TIMEOUT 10)

add_executable(cc1_array_string_ir_tests ArrayStringIRTests.cpp)
target_compile_definitions(cc1_array_string_ir_tests PRIVATE
  CC1_LITERAL_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cc1_array_string_ir_tests PRIVATE
  cc1_codegen cc1_parse cc1_sema tensorium_to_llvm
  cc1_project_options cc1_warnings)
add_test(NAME mlir_literal_array_structure COMMAND cc1_array_string_ir_tests)
set_tests_properties(mlir_literal_array_structure PROPERTIES TIMEOUT 10)

foreach(FIXTURE IN ITEMS characters strings loop_storage global_pointer
                         array_initializer array_locals array_loops array_declarations)
  set(WARNING_ARGS)
  if(FIXTURE STREQUAL "characters")
    list(APPEND WARNING_ARGS -DEXPECTED_WARNING=-Wimplicit-int-conversion)
  endif()
  add_test(NAME mlir_literal_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
      -DEXPECTED_STATUS=0
      ${WARNING_ARGS}
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
  if(CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    add_test(NAME mlir_literal_${FIXTURE}_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1>
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE}
        -DCLANG=${CC1_RUNTIME_CLANG}
        -DUSE_LLVM_MEMORY=ON
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/${FIXTURE}-runtime
        -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
    set_tests_properties(mlir_literal_${FIXTURE}_runtime PROPERTIES TIMEOUT 30)
  endif()
endforeach()

function(cc1_reject_literal fixture diagnostic)
  add_test(NAME mlir_literal_reject_${fixture}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1
      "-DEXPECTED_DIAGNOSTIC=${diagnostic}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
endfunction()
foreach(FIXTURE IN ITEMS array_too_small array_local_too_small array_embedded_too_small array_inherited_too_small)
  cc1_reject_literal(${FIXTURE} "string initializer is too long")
endforeach()
foreach(FIXTURE IN ITEMS array_wrong_element array_nonliteral array_conditional array_multidimensional)
  cc1_reject_literal(${FIXTURE} "array initializer requires a string literal")
endforeach()
foreach(FIXTURE IN ITEMS array_global_const_write array_local_const_write)
  cc1_reject_literal(${FIXTURE} "modifiable lvalue")
endforeach()
cc1_reject_literal(array_conflicting_completion "conflicting declaration")
cc1_reject_literal(array_local_incomplete "incomplete or invalid object type")
foreach(FIXTURE IN ITEMS string_before_start string_after_end string_empty_after_end string_parent_one_past)
  cc1_reject_literal(${FIXTURE} "outside the object or array bounds")
endforeach()
cc1_reject_literal(string_nonconstant "global address offset requires")
cc1_reject_literal(string_offset_overflow "non-overflowing integer constant expression")
cc1_reject_literal(string_pointer_read "requires a global object address")
cc1_reject_literal(string_type "incompatible initializer type")
cc1_reject_literal(string_const_write "modifiable lvalue")
