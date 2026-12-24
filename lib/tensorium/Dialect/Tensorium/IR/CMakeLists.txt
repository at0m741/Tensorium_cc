add_mlir_dialect_library(tensorium_ir
  TensoriumDialect.cpp
  TensoriumTypes.cpp
  TensoriumAttrs.cpp
  TensoriumOps.cpp
  TensoriumRecordOps.cpp
  TensoriumFunctionOps.cpp

  DEPENDS
    TensoriumDialectIncGen
    TensoriumTypesIncGen
    TensoriumAttrsIncGen
    TensoriumOpsIncGen
    TensoriumEnumsIncGen

  LINK_LIBS PUBLIC
    MLIRIR
	MLIRSCFDialect
    MLIRSideEffectInterfaces
)
target_compile_features(tensorium_ir PUBLIC cxx_std_17)

target_include_directories(tensorium_ir PUBLIC
  $<BUILD_INTERFACE:${TENSORIUM_SOURCE_INCLUDE_DIR}>
)

target_include_directories(tensorium_ir SYSTEM PUBLIC
  $<BUILD_INTERFACE:${TENSORIUM_BINARY_INCLUDE_DIR}>
  ${LLVM_INCLUDE_DIRS}
  ${MLIR_INCLUDE_DIRS}
)
