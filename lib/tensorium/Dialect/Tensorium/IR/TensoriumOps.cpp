#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/OpImplementation.h"

#include "tensorium/Dialect/Tensorium/IR/TensoriumEnums.cpp.inc"

#define GET_OP_CLASSES
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.cpp.inc"

mlir::LogicalResult tensorium::AllocaOp::verify() {
  if (mlir::isa<VoidType>(getResult().getType().getPointeeType()))
    return emitOpError("cannot allocate a void object");
  if (!getOperation()
           ->getParentWithTrait<mlir::OpTrait::AutomaticAllocationScope>()) {
    return emitOpError("requires an enclosing automatic allocation scope");
  }

  return mlir::success();
}

mlir::LogicalResult tensorium::LoadOp::verify() {
  if (mlir::isa<VoidType>(getAddress().getType().getPointeeType()))
    return emitOpError("cannot load a void object");
  return mlir::success();
}

mlir::LogicalResult tensorium::StoreOp::verify() {
  if (mlir::isa<VoidType>(getAddress().getType().getPointeeType()))
    return emitOpError("cannot store a void object");
  return mlir::success();
}

static bool isNumericElement(mlir::Type type) {
  return type.isSignlessInteger() || type.isF32() || type.isF64();
}

mlir::LogicalResult tensorium::ZeroFillOp::verify() {
  if (!isNumericElement(getBase().getType().getPointeeType()))
    return emitOpError("requires a pointer to a signless integer, f32 or f64");
  if (getCountAttr().getValue().isNegative())
    return emitOpError("count must be nonnegative");
  return mlir::success();
}

mlir::LogicalResult tensorium::PtrCastOp::verify() {
  auto from = getSource().getType().getPointeeType();
  auto to = getResult().getType().getPointeeType();
  if (!getReinterpret() && from != to && !mlir::isa<VoidType>(from) &&
      !mlir::isa<VoidType>(to))
    return emitOpError(
        "requires identical pointees or a void pointer endpoint without "
        "reinterpret");
  return mlir::success();
}

mlir::LogicalResult tensorium::PtrOffsetOp::verify() {
  if (mlir::isa<VoidType>(getBase().getType().getPointeeType()))
    return emitOpError("cannot offset a void pointer");
  return mlir::success();
}

mlir::LogicalResult tensorium::PtrDiffOp::verify() {
  if (mlir::isa<VoidType>(getLhs().getType().getPointeeType()))
    return emitOpError("cannot subtract void pointers");
  return mlir::success();
}

mlir::LogicalResult tensorium::ArrayDecayOp::verify() {
  auto array = mlir::dyn_cast<ArrayType>(getBase().getType().getPointeeType());
  if (!array ||
      array.getElementType() != getResult().getType().getPointeeType())
    return emitOpError(
        "requires a pointer to an array and a matching element pointer");
  return mlir::success();
}

mlir::LogicalResult tensorium::GlobalOp::verify() {
  if (!mlir::isa<mlir::ModuleOp>((*this)->getParentOp()))
    return emitOpError("must be directly nested in a module");
  auto type = getObjectType();
  if (!mlir::isa<mlir::IntegerType, mlir::FloatType, PtrType, ArrayType,
                 RecordType>(type))
    return emitOpError("requires a supported object type");
  auto initial = getInitialValue();
  if (!initial) {
    if (getLinkage() == GlobalLinkage::internal)
      return emitOpError("internal linkage requires a definition");
    return mlir::success();
  }
  if (mlir::isa<mlir::UnitAttr>(*initial))
    return mlir::success();
  if (auto dense = mlir::dyn_cast<mlir::DenseElementsAttr>(*initial)) {
    auto array = mlir::dyn_cast<ArrayType>(type);
    auto shaped = mlir::dyn_cast<mlir::RankedTensorType>(dense.getType());
    if (!array || !shaped || shaped.getRank() != 1 ||
        !isNumericElement(array.getElementType()) ||
        array.getElementType() != shaped.getElementType() ||
        array.getSize() != static_cast<uint64_t>(shaped.getDimSize(0)))
      return emitOpError("dense initializer must match the element type and "
                         "extent of a one-dimensional numeric array");
    return mlir::success();
  }
  if (auto bytes = mlir::dyn_cast<mlir::StringAttr>(*initial)) {
    auto array = mlir::dyn_cast<ArrayType>(type);
    if (!array || !array.getElementType().isInteger(8))
      return emitOpError(
          "byte initializer requires a one-dimensional i8 array");
    if (static_cast<uint64_t>(array.getSize()) != bytes.getValue().size())
      return emitOpError("byte initializer length must match the array extent");
    return mlir::success();
  }
  if (mlir::isa<GlobalAddressAttr>(*initial)) {
    if (!mlir::isa<PtrType>(type))
      return emitOpError(
          "global address initializer requires a pointer object");
    return mlir::success();
  }
  if (auto floating = mlir::dyn_cast<mlir::FloatAttr>(*initial)) {
    if (floating.getType() != type || (!type.isF32() && !type.isF64()))
      return emitOpError(
          "floating initializer requires a matching f32 or f64 object");
    return mlir::success();
  }
  auto integer = mlir::dyn_cast<mlir::IntegerAttr>(*initial);
  if (!integer || integer.getType() != type)
    return emitOpError(
        "requires a matching integer initializer or unit zero initializer");
  return mlir::success();
}

mlir::LogicalResult
tensorium::GlobalOp::verifySymbolUses(mlir::SymbolTableCollection &symbols) {
  auto initial = getInitialValue();
  auto address = initial ? mlir::dyn_cast<GlobalAddressAttr>(*initial)
                         : GlobalAddressAttr{};
  if (!address)
    return mlir::success();
  auto target =
      symbols.lookupNearestSymbolFrom<GlobalOp>(*this, address.getGlobal());
  if (!target)
    return emitOpError(
        "address initializer references an undefined Tensorium global");
  auto pointer = mlir::dyn_cast<PtrType>(getObjectType());
  auto pointee = address.getPointeeType(target.getObjectType());
  if (mlir::failed(pointee))
    return emitOpError(
        "address initializer has an invalid or out-of-bounds array path");
  if (auto castType = address.getCastType()) {
    if (!pointer || castType != pointer.getPointeeType())
      return emitOpError("address cast type must match the destination pointee");
    return mlir::success();
  }
  if (!pointer || (pointer.getPointeeType() != *pointee &&
                   !mlir::isa<VoidType>(pointer.getPointeeType())))
    return emitOpError("address initializer pointee type does not match the "
                       "referenced global");
  return mlir::success();
}

mlir::LogicalResult
tensorium::GetGlobalOp::verifySymbolUses(mlir::SymbolTableCollection &symbols) {
  auto global = symbols.lookupNearestSymbolFrom<GlobalOp>(*this, getNameAttr());
  if (!global)
    return emitOpError("references an undefined Tensorium global");
  if (global.getObjectType() != getResult().getType().getPointeeType())
    return emitOpError(
        "pointer pointee type does not match the global object type");
  return mlir::success();
}
