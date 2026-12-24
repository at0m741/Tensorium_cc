#include "tensorium/Dialect/Tensorium/IR/TensoriumDialect.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"

#include "mlir/Dialect/SCF/IR/SCF.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumAttrs.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumDialect.cpp.inc"

void tensorium::TensoriumDialect::initialize() {
  registerTypes();
  registerAttributes();

  addOperations<
#define GET_OP_LIST
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.cpp.inc"
      >();
}

mlir::LogicalResult tensorium::TensoriumDialect::verifyOperationAttribute(
    mlir::Operation *op, mlir::NamedAttribute attr) {

  auto name = attr.getName().getValue();

  bool marker = name == kAnalyzeAttrName || name == kPreserveAttrName;

  if (!marker && name != kVectorizeAttrName)
    return mlir::success();

  if (!mlir::isa<mlir::scf::ForOp>(op))
    return op->emitOpError() << "'" << name << "' requires scf.for";

  if (marker && !mlir::isa<mlir::UnitAttr>(attr.getValue()))
    return op->emitOpError() << "'" << name << "' requires a unit attribute";

  if (name == kVectorizeAttrName && !mlir::isa<VectorizeAttr>(attr.getValue()))
    return op->emitOpError()
           << "'" << name << "' requires #tensorium.vectorize";

  return mlir::success();
}
