function(check_pragma name mode source)
  add_test(NAME pragma_${name}
    COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/${source}
      -DMODE=${mode} -DCHECK=${name}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckPragma.cmake)
endfunction()

check_pragma(preprocess -E ../preprocessor/pragma_tensorium.c)
check_pragma(ast --dump-ast ../preprocessor/pragma_tensorium.c)
check_pragma(width --dump-sema ../Sema/pragma_vectorize.c)
check_pragma(scopes --dump-sema valid/scopes.c)

function(reject_pragma fixture location diagnostic)
  add_test(NAME pragma_reject_${fixture}
    COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1 "-DEXPECTED_DIAGNOSTIC=${location}: error: ${diagnostic}"
      ${ARGN} -P ${PROJECT_SOURCE_DIR}/Tests/CheckParserCLI.cmake)
endfunction()

reject_pragma(empty 2:1 "expected a directive after #pragma tensorium")
reject_pragma(unknown 2:24 "unknown Tensorium loop directive 'bogus'")
reject_pragma(missing_for 3:3 "expected a for loop after Tensorium loop pragma")
reject_pragma(missing_equal 2:40 "expected '=' after width")
reject_pragma(missing_paren 2:40 "expected ')' after vector width")
reject_pragma(trailing 2:33 "unexpected tokens after Tensorium loop pragma")
reject_pragma(duplicate 4:1 "duplicate Tensorium loop directive 'vectorize'"
  "-DEXPECTED_NOTE=2:1: note: previous directive is here")
reject_pragma(zero 2:40 "vectorization width must be positive")
reject_pragma(negative 2:40 "vectorization width must be positive")
reject_pragma(nonconstant 2:40 "vectorization width requires an integer constant expression")
reject_pragma(overflow 2:40 "signed overflow in vectorization width")
reject_pragma(division 2:40 "division by zero in vectorization width")
reject_pragma(induction 2:40 "use of undeclared identifier 'i'")

if(CC1_ENABLE_MLIR AND CC1_MLIR_TRANSLATE AND CC1_RUNTIME_CLANG)
  add_test(NAME pragma_scopes_runtime
    COMMAND ${CMAKE_COMMAND} -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/valid/scopes.c
      -DTENSORIUM_OPT=$<TARGET_FILE:tensorium-opt>
      -DMLIR_TRANSLATE=${CC1_MLIR_TRANSLATE} -DCLANG=${CC1_RUNTIME_CLANG}
      -DUSE_LLVM_MEMORY=ON
      -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/scopes-runtime
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRForRuntime.cmake)
  set_tests_properties(pragma_scopes_runtime PROPERTIES TIMEOUT 30)
endif()
