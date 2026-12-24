add_executable(tensorium_ir_tests TensoriumIRTests.cpp)
target_link_libraries(tensorium_ir_tests PRIVATE
  tensorium_ir MLIRParser MLIRFuncDialect cc1_project_options cc1_warnings
)
add_test(NAME tensorium_ir COMMAND tensorium_ir_tests)
set_tests_properties(tensorium_ir PROPERTIES TIMEOUT 10)

add_test(NAME tensorium_loop_attributes
  COMMAND tensorium-opt --verify-roundtrip
    ${PROJECT_SOURCE_DIR}/Tests/MLIR/tensorium_loop_attributes.mlir)
add_test(NAME tensorium_loop_attributes_invalid
  COMMAND tensorium-opt --split-input-file --verify-diagnostics
    ${PROJECT_SOURCE_DIR}/Tests/MLIR/tensorium_loop_attributes_invalid.mlir)
set_tests_properties(tensorium_loop_attributes tensorium_loop_attributes_invalid
  PROPERTIES TIMEOUT 10)
