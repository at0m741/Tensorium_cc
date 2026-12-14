#include "mlir/IR/BuiltinOps.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "llvm/Support/MathExtras.h"

mlir::LogicalResult tensorium::RecordDefOp::verify() {
  if (!mlir::isa<mlir::ModuleOp>((*this)->getParentOp()))
    return emitOpError("must be directly nested in a module");
  if (getFields().empty() || getOffsets().size() != getFields().size())
    return emitOpError("requires at least one field and one offset per field");
  if (getSizeAttr().getInt() <= 0 || getAlignmentAttr().getInt() <= 0 ||
      !llvm::isPowerOf2_64(getAlignment()) || getSize() % getAlignment())
    return emitOpError(
        "requires a positive size divisible by a power-of-two alignment");
  int64_t previous = -1;
  for (auto [index, attr] : llvm::enumerate(getFields())) {
    auto type = mlir::cast<mlir::TypeAttr>(attr).getValue();
    if (!mlir::isa<mlir::IntegerType, mlir::FloatType, PtrType, ArrayType,
                   RecordType>(type))
      return emitOpError("requires supported object field types");
    auto offset = getOffsets()[index];
    if (offset < 0 || offset >= getSizeAttr().getInt() ||
        ((getIsUnion() || index == 0) ? offset != 0 : offset <= previous))
      return emitOpError("invalid field offset at index ") << index;
    previous = offset;
  }
  return mlir::success();
}

mlir::LogicalResult
tensorium::FieldAddrOp::verifySymbolUses(mlir::SymbolTableCollection &symbols) {
  auto record =
      mlir::dyn_cast<RecordType>(getBase().getType().getPointeeType());
  if (!record)
    return emitOpError("requires a pointer to a record");
  auto def =
      symbols.lookupNearestSymbolFrom<RecordDefOp>(*this, record.getName());
  if (!def)
    return emitOpError("requires a record definition for ") << record.getName();
  if (getIndex() >= def.getFields().size())
    return emitOpError("field index is out of bounds");
  auto field = mlir::cast<mlir::TypeAttr>(def.getFields()[getIndex()]);
  if (getResult().getType().getPointeeType() != field.getValue())
    return emitOpError("result pointer must match the declared field type");
  return mlir::success();
}
