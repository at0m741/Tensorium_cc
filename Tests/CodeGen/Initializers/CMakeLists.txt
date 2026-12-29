add_executable(cc1_init_list_ir_tests InitListIRTests.cpp)
target_compile_definitions(cc1_init_list_ir_tests PRIVATE
  CC1_INIT_LIST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cc1_init_list_ir_tests PRIVATE
  cc1_codegen cc1_parse cc1_sema tensorium_to_llvm
  cc1_project_options cc1_warnings)
add_test(NAME mlir_initializer_structure COMMAND cc1_init_list_ir_tests)
set_tests_properties(mlir_initializer_structure PROPERTIES TIMEOUT 10)

foreach(FIXTURE IN ITEMS globals locals loops declarations floating_array dot)
  set(WARNING_ARGS)
  if(FIXTURE STREQUAL "globals" OR FIXTURE STREQUAL "locals")
    list(APPEND WARNING_ARGS -DEXPECTED_WARNING=-Wimplicit-int-conversion)
  endif()
  add_test(NAME mlir_initializer_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
      -DEXPECTED_STATUS=0
      ${WARNING_ARGS}
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
  if(CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    add_test(NAME mlir_initializer_${FIXTURE}_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1>
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE}
        -DLLVM_AS=${CC1_LLVM_AS}
        -DCLANG=${CC1_RUNTIME_CLANG}
        -DUSE_LLVM_MEMORY=ON
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/${FIXTURE}-runtime
        -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
    set_tests_properties(mlir_initializer_${FIXTURE}_runtime PROPERTIES TIMEOUT 30)
  endif()
endforeach()

function(cc1_reject_initializer fixture diagnostic)
  add_test(NAME mlir_initializer_reject_${fixture}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1
      "-DEXPECTED_DIAGNOSTIC=${diagnostic}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
endfunction()
foreach(FIXTURE IN ITEMS excess_global excess_local inherited_excess floating_excess)
  cc1_reject_initializer(${FIXTURE} "too many initializers for the array")
endforeach()
cc1_reject_initializer(empty "empty initializer lists are not allowed in C99")
cc1_reject_initializer(designated "designated initializers are not implemented")
foreach(FIXTURE IN ITEMS multidimensional pointer_array)
  cc1_reject_initializer(${FIXTURE} "one-dimensional array of arithmetic elements")
endforeach()
foreach(FIXTURE IN ITEMS floating_nonconstant floating_global_load)
  cc1_reject_initializer(${FIXTURE} "global floating initializer requires a supported constant expression")
endforeach()
cc1_reject_initializer(floating_overflow "floating conversion out of range")
cc1_reject_initializer(floating_division_zero "division by zero in global floating initializer")
cc1_reject_initializer(wrong_element "incompatible initializer type")
foreach(FIXTURE IN ITEMS scalar_excess nested_scalar)
  cc1_reject_initializer(${FIXTURE} "scalar brace initializer requires one expression")
endforeach()
cc1_reject_initializer(missing_brace "expected '}' after initializer list")
cc1_reject_initializer(missing_element "expected expression")
cc1_reject_initializer(nonconstant "global array initializer requires supported integer constant expressions")
cc1_reject_initializer(overflow "signed overflow in global array initializer")
cc1_reject_initializer(division_zero "division by zero in global array initializer")
cc1_reject_initializer(conflicting "conflicting declaration")
cc1_reject_initializer(const_write "modifiable lvalue")
cc1_reject_initializer(self_sizeof "sizeof")
cc1_reject_initializer(local_self_sizeof "sizeof")
