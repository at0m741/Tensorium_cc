#include "mopt/Analysis/MemoryAccess.h"

#include "mlir/Dialect/MemRef/IR/MemRef.h"
#include "mlir/IR/BuiltinTypes.h"

using namespace mlir;

namespace {
template <typename Op>
mopt::MemoryAccess extractMemRefAccess(Op op, mopt::MemoryAccessKind kind) {
  mopt::MemoryAccess access;

  access.kind = kind;
  access.base = op.getMemRef();
  access.elementType = op.getMemRefType().getElementType();

  auto indices = op.getIndices();

  access.indices.append(indices.begin(), indices.end());

  return access;
}
}; // namespace

std::optional<mopt::MemoryAccess>
mopt::extractMemoryAccess(mlir::Operation *op) {
  if (!op)
    return std::nullopt;

  if (auto load = dyn_cast<memref::LoadOp>(op))
    return extractMemRefAccess(load, MemoryAccessKind::Load);

  if (auto store = dyn_cast<memref::StoreOp>(op))
    return extractMemRefAccess(store, MemoryAccessKind::Store);

  return std::nullopt;
}
