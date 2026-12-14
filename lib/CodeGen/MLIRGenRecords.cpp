#include "cc1/AST/TypeLayout.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "tensorium/Support/Builders.h"
#include <limits>

mlir::Type MLIRGen::lowerRecord(const Type &type, SourceLoc loc) {
  const auto *decl = type.getRecordDecl();
  if (!decl) {
    diag.error(loc, "record type has no declaration");
    return {};
  }
  if (auto existing = records.lookup(decl))
    return existing;

  // Reserve identity before walking fields so recursive pointers terminate.
  auto name = ".tensorium.record." + std::to_string(records.size());
  if (!decl->name.empty())
    name += "." + decl->name;
  auto *context = builder.getContext();
  auto record = tensorium::RecordType::get(
      context, mlir::FlatSymbolRefAttr::get(context, name));
  records[decl] = record;
  if (!decl->isComplete())
    return record;

  auto layout = getTypeLayout(type, target);
  if (!layout || layout->size > std::numeric_limits<int64_t>::max()) {
    diag.error(loc, "record layout exceeds the supported object size");
    return {};
  }
  llvm::SmallVector<mlir::Type> fields;
  for (const auto *field : decl->getFields()) {
    // Darwin FILE contains private callbacks. Preserve their pointer-sized
    // slots without enabling indirect calls through these fields.
    if (field->loc.systemHeader && field->type->isPointer() &&
        field->type->pointee->isFunction()) {
      fields.push_back(
          tensorium::PtrType::get(context, tensorium::VoidType::get(context)));
      continue;
    }
    if (field->type->quals.isVolatile) {
      diag.error(field->loc,
                 "MLIR generation does not support volatile fields yet");
      return {};
    }
    auto fieldType = lowerType(*field->type, field->loc);
    if (!fieldType)
      return {};
    fields.push_back(fieldType);
  }
  llvm::SmallVector<int64_t> offsets(layout->fieldOffsets.begin(),
                                     layout->fieldOffsets.end());
  auto *parent = builder.getInsertionBlock()->getParentOp();
  auto module = mlir::dyn_cast<mlir::ModuleOp>(parent);
  if (!module)
    module = parent->getParentOfType<mlir::ModuleOp>();
  mlir::OpBuilder::InsertionGuard guard(builder);
  builder.setInsertionPointToStart(module.getBody());
  tensorium::createOp<tensorium::RecordDefOp>(
      builder, builder.getUnknownLoc(), name, builder.getTypeArrayAttr(fields),
      layout->size, layout->alignment, offsets, type.isUnion());
  return record;
}
