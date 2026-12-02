add_executable(cc1_operator_tests OperatorIRTests.cpp)
target_compile_definitions(cc1_operator_tests PRIVATE
  CC1_OPERATOR_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cc1_operator_tests PRIVATE
  cc1_codegen cc1_parse cc1_sema cc1_project_options cc1_warnings)
add_test(NAME mlir_operator_structure COMMAND cc1_operator_tests)
set_tests_properties(mlir_operator_structure PROPERTIES TIMEOUT 10)

foreach(FIXTURE IN ITEMS arithmetic bits_shifts compound logical conditional_comma
                         control_flow constants)
  add_test(NAME mlir_operator_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
      -DEXPECTED_STATUS=0
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
  if(CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    add_test(NAME mlir_operator_${FIXTURE}_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1>
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE}
        -DCLANG=${CC1_RUNTIME_CLANG}
        -DUSE_LLVM_MEMORY=ON
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/${FIXTURE}-runtime
        -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
    set_tests_properties(mlir_operator_${FIXTURE}_runtime PROPERTIES TIMEOUT 30)
  endif()
endforeach()

function(cc1_reject_operator fixture diagnostic)
  add_test(NAME mlir_operator_reject_${fixture}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1
      "-DEXPECTED_DIAGNOSTIC=${diagnostic}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
endfunction()
foreach(FIXTURE IN ITEMS division_zero remainder_zero)
  cc1_reject_operator(${FIXTURE} "division by zero in global initializer")
endforeach()
foreach(FIXTURE IN ITEMS division_overflow remainder_overflow shift_overflow)
  cc1_reject_operator(${FIXTURE} "signed overflow in global initializer")
endforeach()
foreach(FIXTURE IN ITEMS shift_negative shift_width shift_large_rhs shift_negative_value)
  cc1_reject_operator(${FIXTURE} "invalid shift in global initializer")
endforeach()
cc1_reject_operator(constant_comma "supported integer constant expression")
