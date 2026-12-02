add_executable(cc1_literal_ir_tests LiteralIRTests.cpp)
target_compile_definitions(cc1_literal_ir_tests PRIVATE
  CC1_LITERAL_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cc1_literal_ir_tests PRIVATE
  cc1_codegen cc1_parse cc1_sema tensorium_to_llvm MLIRParser
  cc1_project_options cc1_warnings)
add_test(NAME mlir_literal_structure COMMAND cc1_literal_ir_tests)
set_tests_properties(mlir_literal_structure PROPERTIES TIMEOUT 10)

foreach(FIXTURE IN ITEMS characters strings loop_storage)
  add_test(NAME mlir_literal_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/${FIXTURE}.c
      -DEXPECTED_STATUS=0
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

foreach(FIXTURE IN ITEMS global_pointer array_initializer)
  if(FIXTURE STREQUAL "global_pointer")
    set(DIAGNOSTIC "global pointer initializer requires a global object address")
  else()
    set(DIAGNOSTIC "incompatible initializer type")
  endif()
  add_test(NAME mlir_literal_reject_${FIXTURE}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${FIXTURE}.c
      -DEXPECTED_STATUS=1
      "-DEXPECTED_DIAGNOSTIC=${DIAGNOSTIC}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
endforeach()
