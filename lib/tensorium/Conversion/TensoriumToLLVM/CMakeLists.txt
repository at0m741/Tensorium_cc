add_mlir_conversion_library(tensorium_to_llvm
  TensoriumToLLVM.cpp
  TensoriumToLLVMCalls.cpp
  TensoriumToLLVMRecords.cpp
  LINK_LIBS PUBLIC
   tensorium_ir
   MLIRLLVMCommonConversion
   MLIRLLVMDialect
   MLIRTargetLLVMIRExport
   MLIRArithToLLVM
   MLIRControlFlowToLLVM
   MLIRSCFToControlFlow
   MLIRFuncToLLVM
   MLIRPass
 )
target_compile_features(tensorium_to_llvm PUBLIC cxx_std_17)
