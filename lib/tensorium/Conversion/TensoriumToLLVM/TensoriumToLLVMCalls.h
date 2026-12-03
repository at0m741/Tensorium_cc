#pragma once
namespace mlir {
class LLVMTypeConverter;
class RewritePatternSet;
} // namespace mlir
namespace tensorium::detail {
void populateExternalCallToLLVMConversionPatterns(
    mlir::LLVMTypeConverter &converter, mlir::RewritePatternSet &patterns);
}
