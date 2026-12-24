add_codegen_analysis_test(cc1_loop_analysis_tests LoopAnalysisTests.cpp)

foreach(group IN ITEMS canonical noncanonical pragmas)
  add_test(NAME loop_analysis_${group} COMMAND cc1_loop_analysis_tests ${group})
  set_tests_properties(loop_analysis_${group} PROPERTIES TIMEOUT 10)
endforeach()

if(CC1_ENABLE_MLIR)
  add_codegen_analysis_test(cc1_loop_ir_tests LoopIRTests.cpp)
  target_link_libraries(cc1_loop_ir_tests PRIVATE tensorium_to_llvm)
  foreach(group IN ITEMS bounds directives fallback)
    add_test(NAME mlir_loop_${group} COMMAND cc1_loop_ir_tests ${group})
    set_tests_properties(mlir_loop_${group} PROPERTIES TIMEOUT 10)
  endforeach()

  if(CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    add_test(NAME mlir_loop_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1>
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE}
        -DCLANG=${CC1_RUNTIME_CLANG}
        -DUSE_LLVM_MEMORY=ON
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/structured.c
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/structured-runtime
        -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
    set_tests_properties(mlir_loop_runtime PROPERTIES TIMEOUT 30)
  endif()
endif()
