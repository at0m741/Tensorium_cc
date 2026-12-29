add_executable(cc1_variadic_ir_tests VariadicIRTests.cpp)
target_compile_definitions(cc1_variadic_ir_tests PRIVATE
  CC1_VARIADIC_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cc1_variadic_ir_tests PRIVATE
  cc1_codegen cc1_parse cc1_sema tensorium_to_llvm tensorium_to_memref MLIRParser MLIRTransforms
  cc1_project_options cc1_warnings)
add_test(NAME mlir_variadic_structure COMMAND cc1_variadic_ir_tests)
set_tests_properties(mlir_variadic_structure PROPERTIES TIMEOUT 10)

if(LLVM_VERSION_MAJOR GREATER_EQUAL 24)
  find_program(CC1_LLVM_AS NAMES llvm-as HINTS "${LLVM_TOOLS_BINARY_DIR}"
    NO_DEFAULT_PATH)
endif()

foreach(FIXTURE IN ITEMS printf abi)
  add_test(NAME mlir_variadic_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
      -DEXPECTED_STATUS=0
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
  if(CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    set(RUNNER)
    if(FIXTURE STREQUAL "abi")
      set(RUNNER ${CMAKE_CURRENT_SOURCE_DIR}/VariadicRuntime.c)
    endif()
    add_test(NAME mlir_variadic_${FIXTURE}_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1>
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE}
        -DLLVM_AS=${CC1_LLVM_AS}
        -DCLANG=${CC1_RUNTIME_CLANG}
        -DUSE_LLVM_MEMORY=ON
        -DRUNNER=${RUNNER}
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/${FIXTURE}-runtime
        -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
    set_tests_properties(mlir_variadic_${FIXTURE}_runtime PROPERTIES TIMEOUT 30)
  endif()
endforeach()

function(cc1_reject_variadic fixture diagnostic)
  add_test(NAME mlir_variadic_reject_${fixture}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1
      "-DEXPECTED_DIAGNOSTIC=${diagnostic}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
endfunction()
foreach(FIXTURE IN ITEMS definition static static_redeclaration)
  cc1_reject_variadic(${FIXTURE} "only external variadic declarations")
endforeach()
cc1_reject_variadic(long_double_argument "variadic arguments currently require promoted integers, double or object pointers")
foreach(FIXTURE IN ITEMS narrow_fixed floating_fixed)
  cc1_reject_variadic(${FIXTURE} "variadic fixed parameters currently require full-width integers")
endforeach()
cc1_reject_variadic(missing_fixed "incorrect number of arguments")
cc1_reject_variadic(wrong_fixed "incompatible argument type")
cc1_reject_variadic(conflicting "conflicting declaration")
cc1_reject_variadic(void_argument "default argument promotion requires a complete object type")
