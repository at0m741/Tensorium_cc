foreach(fixture IN ITEMS tokens scopes bounds)
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/valid/${fixture}.c")
  add_test(NAME sema_enum_${fixture}
    COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1> -DSOURCE=${source}
      -DEXPECTED_STATUS=0 -P ${PROJECT_SOURCE_DIR}/Tests/CheckParserCLI.cmake)
  if(CC1_ENABLE_MLIR AND CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
    add_test(NAME mlir_enum_${fixture}_runtime
      COMMAND ${CMAKE_COMMAND}
        -DCC1=$<TARGET_FILE:cc1> -DSOURCE=${source}
        -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
        -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE} -DCLANG=${CC1_RUNTIME_CLANG}
        -DUSE_LLVM_MEMORY=ON
        -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/${fixture}-runtime
        -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
    set_tests_properties(mlir_enum_${fixture}_runtime PROPERTIES TIMEOUT 30)
  endif()
endforeach()

function(reject_enum fixture column diagnostic)
  add_test(NAME sema_enum_reject_${fixture}
    COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1 "-DEXPECTED_DIAGNOSTIC=1:${column}: error: ${diagnostic}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckParserCLI.cmake)
endfunction()

reject_enum(empty 10 "expected an enumerator name")
reject_enum(duplicate 11 "conflicting declaration of 'A'")
reject_enum(redefinition 15 "redefinition of 'enum E'")
reject_enum(tag_kind 11 "conflicting tag kind for 'E'")
reject_enum(forward_reference 12 "use of undeclared identifier 'B'")
reject_enum(nonconstant 19 "enumerator value requires an integer constant expression")
reject_enum(overflow 24 "implicit enumerator value overflows 'int'")
reject_enum(range 12 "enumerator value is outside the range of 'int'")
reject_enum(division 12 "division by zero in enumerator value")
reject_enum(shift 12 "invalid shift in enumerator value")
reject_enum(assignment 30 "assignment requires a modifiable lvalue")
reject_enum(negative_bound 7 "array size must be positive")
reject_enum(bound_overflow 7 "signed overflow in array bound")
reject_enum(parameter_shadow 36 "array bound requires an integer constant expression")
reject_enum(variable_bound 23 "array bound requires an integer constant expression")
