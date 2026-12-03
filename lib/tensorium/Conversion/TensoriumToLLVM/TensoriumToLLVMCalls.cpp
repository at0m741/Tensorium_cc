#include "TensoriumToLLVMCalls.h"
#include "mlir/Conversion/LLVMCommon/TypeConverter.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "tensorium/Support/Builders.h"

using namespace mlir;
namespace {
LLVM::LLVMFunctionType convertSignature(FunctionType signature, bool variadic,
                                        const TypeConverter &converter) {
  SmallVector<Type> inputs;
  if (failed(converter.convertTypes(signature.getInputs(), inputs)))
    return {};
  Type result = LLVM::LLVMVoidType::get(signature.getContext());
  if (signature.getNumResults()) {
    result = converter.convertType(signature.getResult(0));
    if (!result)
      return {};
  }
  return LLVM::LLVMFunctionType::get(result, inputs, variadic);
}

struct ExternalFunctionLowering : OpConversionPattern<tensorium::ExternFuncOp> {
  using OpConversionPattern::OpConversionPattern;
  LogicalResult
  matchAndRewrite(tensorium::ExternFuncOp op, OpAdaptor,
                  ConversionPatternRewriter &rewriter) const override {
    auto signature = convertSignature(op.getFunctionType(), op.getVariadic(),
                                      *getTypeConverter());
    if (!signature)
      return rewriter.notifyMatchFailure(
          op, "unsupported external function signature");
    tensorium::createOp<LLVM::LLVMFuncOp>(rewriter, op.getLoc(),
                                          op.getSymName(), signature,
                                          LLVM::Linkage::External);
    rewriter.eraseOp(op);
    return success();
  }
};

struct ExternalCallLowering : OpConversionPattern<tensorium::CallOp> {
  using OpConversionPattern::OpConversionPattern;
  LogicalResult
  matchAndRewrite(tensorium::CallOp op, OpAdaptor adaptor,
                  ConversionPatternRewriter &rewriter) const override {
    auto *symbol = SymbolTable::lookupNearestSymbolFrom(op, op.getCalleeAttr());
    LLVM::LLVMFunctionType signature;
    if (auto function = dyn_cast_or_null<tensorium::ExternFuncOp>(symbol))
      signature = convertSignature(function.getFunctionType(),
                                   function.getVariadic(), *getTypeConverter());
    else if (auto function = dyn_cast_or_null<LLVM::LLVMFuncOp>(symbol))
      signature = function.getFunctionType();
    if (!signature)
      return rewriter.notifyMatchFailure(
          op, "cannot resolve external callee signature");
    auto call = tensorium::createOp<LLVM::CallOp>(rewriter, op.getLoc(),
                                                  signature, op.getCalleeAttr(),
                                                  adaptor.getArguments());
    rewriter.replaceOp(op, call->getResults());
    return success();
  }
};
} // namespace

void tensorium::detail::populateExternalCallToLLVMConversionPatterns(
    LLVMTypeConverter &converter, RewritePatternSet &patterns) {
  patterns.add<ExternalFunctionLowering, ExternalCallLowering>(
      converter, patterns.getContext());
}
