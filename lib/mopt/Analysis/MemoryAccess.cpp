#include "mopt/Analysis/MemoryAccess.h"

#include "mlir/Dialect/MemRef/IR/MemRef.h"
#include "mlir/IR/BuiltinTypes.h"
#include "llvm/Support/MathExtras.h"

#include <utility>

using namespace mlir;

namespace {
template <typename Op>
mopt::MemoryAccess extractMemRefAccess(Op op, mopt::MemoryAccessKind kind) {
  mopt::MemoryAccess access;

  access.kind = kind;
  access.base = op.getMemRef();
  auto type = op.getMemRefType();
  access.elementType = type.getElementType();

  auto indices = op.getIndices();
  access.indices.append(indices.begin(), indices.end());

  // A fixed base offset cancels when comparing successive iterations.
  llvm::SmallVector<int64_t, 4> strides;
  int64_t offset;
  if (failed(type.getStridesAndOffset(strides, offset)))
    return access;
  for (int64_t stride : strides)
    if (ShapedType::isDynamic(stride))
      return access;

  access.layoutStrides = std::move(strides);
  return access;
}
} // namespace

std::optional<int64_t> mopt::MemoryAccess::computePhysicalStride(
    llvm::ArrayRef<std::optional<int64_t>> dimensionStrides) const {
  if (!layoutStrides || layoutStrides->size() != dimensionStrides.size())
    return std::nullopt;

  int64_t result = 0;
  for (size_t i = 0; i < dimensionStrides.size(); ++i) {
    int64_t contribution;
    if (!dimensionStrides[i] ||
        llvm::MulOverflow(*dimensionStrides[i], (*layoutStrides)[i],
                          contribution) ||
        llvm::AddOverflow(result, contribution, result))
      return std::nullopt;
  }
  return result;
}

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
