#include "mlir/IR/BuiltinOps.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"

namespace {
bool abiScalar(mlir::Type type) {
  if (auto integer = mlir::dyn_cast<mlir::IntegerType>(type))
    return integer.isSignless() &&
           (integer.getWidth() == 32 || integer.getWidth() == 64);
  return mlir::isa<tensorium::PtrType>(type);
}

bool promotedVariadicScalar(mlir::Type type) {
  return abiScalar(type) || type.isF64();
}
} // namespace

mlir::LogicalResult tensorium::ExternFuncOp::verify() {
  if (!mlir::isa<mlir::ModuleOp>((*this)->getParentOp()))
    return emitOpError("must be directly nested in a module");
  auto signature = getFunctionType();
  if (getVariadic() && signature.getNumInputs() == 0)
    return emitOpError("variadic declarations require a fixed parameter");
  if (signature.getNumResults() > 1)
    return emitOpError("external declarations support at most one result");
  for (auto type : signature.getInputs())
    if (!abiScalar(type))
      return emitOpError(
          "fixed parameters require i32, i64 or object pointers");
  for (auto type : signature.getResults())
    if (!abiScalar(type))
      return emitOpError("results require i32, i64 or object pointers");
  return mlir::success();
}

mlir::LogicalResult
tensorium::CallOp::verifySymbolUses(mlir::SymbolTableCollection &symbols) {
  auto callee =
      symbols.lookupNearestSymbolFrom<ExternFuncOp>(*this, getCalleeAttr());
  if (!callee)
    return emitOpError("requires a declared Tensorium external function");
  auto signature = callee.getFunctionType();
  if (getArguments().size() < signature.getNumInputs() ||
      (!callee.getVariadic() &&
       getArguments().size() != signature.getNumInputs()))
    return emitOpError(
        "argument count does not match the external declaration");
  if (getResultTypes() != signature.getResults())
    return emitOpError("result types do not match the external declaration");
  for (unsigned i = 0; i < getArguments().size(); ++i) {
    auto type = getArguments()[i].getType();
    if (i < signature.getNumInputs()) {
      if (type != signature.getInput(i))
        return emitOpError(
            "fixed argument type does not match the external declaration");
    } else if (!promotedVariadicScalar(type)) {
      return emitOpError(
          "variadic arguments require promoted i32, i64, f64 or object pointers");
    }
  }
  return mlir::success();
}
