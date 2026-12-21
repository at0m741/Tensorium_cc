foreach(fixture IN ITEMS dispatch fallthrough nested width labels)
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/valid/${fixture}.c")
  add_test(NAME sema_switch_${fixture}
    COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1> -DSOURCE=${source}
      -DEXPECTED_STATUS=0 -P ${PROJECT_SOURCE_DIR}/Tests/CheckParserCLI.cmake)
  if(CC1_ENABLE_MLIR AND CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    add_test(NAME mlir_switch_${fixture}_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1> -DSOURCE=${source}
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE} -DCLANG=${CC1_RUNTIME_CLANG}
        -DUSE_LLVM_MEMORY=ON
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/${fixture}-runtime
        -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
    set_tests_properties(mlir_switch_${fixture}_runtime PROPERTIES TIMEOUT 30)
  endif()
endforeach()

function(reject_switch fixture column diagnostic)
  add_test(NAME sema_switch_reject_${fixture}
    COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1 "-DEXPECTED_DIAGNOSTIC=1:${column}: error: ${diagnostic}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckParserCLI.cmake)
endfunction()

reject_switch(case_outside 16 "case label outside switch")
reject_switch(default_outside 16 "default label outside switch")
reject_switch(pointer 26 "switch requires an integer expression")
reject_switch(floating 28 "switch requires an integer expression")
reject_switch(duplicate 40 "duplicate case value after conversion to 'int'")
reject_switch(converted 46 "duplicate case value after conversion to 'unsigned int'")
reject_switch(defaults 41 "multiple default labels in one switch")
reject_switch(continue 38 "continue outside loop")
reject_switch(nonconstant 35 "case label requires an integer constant expression")
reject_switch(overflow 35 "signed overflow in case label")
reject_switch(division 35 "division by zero in case label")
reject_switch(colon 37 "expected ':' after case value")
reject_switch(no_statement 39 "expected a statement after switch label")
reject_switch(declaration 38 "expected a statement after switch label")
