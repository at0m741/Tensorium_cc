set(SCALARS "${CMAKE_CURRENT_SOURCE_DIR}/valid/scalars.c")

add_executable(cc1_floating_ir_tests FloatingIRTests.cpp)
target_link_libraries(cc1_floating_ir_tests PRIVATE
  cc1_frontend MLIRParser cc1_project_options cc1_warnings)
target_include_directories(cc1_floating_ir_tests SYSTEM PRIVATE
  ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
add_test(NAME mlir_floating_structure COMMAND cc1_floating_ir_tests "${SCALARS}")

function(cc1_reject_floating fixture diagnostic)
  add_test(NAME mlir_floating_reject_${fixture}
    COMMAND ${CMAKE_COMMAND}
      -DCC1=$<TARGET_FILE:cc1>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/invalid/${fixture}.c
      -DEXPECTED_STATUS=1
      "-DEXPECTED_DIAGNOSTIC=${diagnostic}"
      -P ${PROJECT_SOURCE_DIR}/Tests/CheckMLIRFixture.cmake)
endfunction()

cc1_reject_floating(overflow "floating literal is out of range for 'float'")
cc1_reject_floating(underflow "floating literal is out of range for 'float'")
cc1_reject_floating(main "main cannot have a floating-point return type")
cc1_reject_floating(variadic_return "variadic functions with floating-point results")
cc1_reject_floating(remainder "invalid operands to binary operator")
cc1_reject_floating(bitwise "invalid operands to binary operator")
