#pragma once

#include "mlir/IR/Operation.h"
#include "mlir/IR/Types.h"
#include "mlir/IR/Value.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace mopt {
enum class MemoryAccessKind { Load, Store };
struct LinearIndexExpr {
  int64_t coefficient = 0;
  int64_t offset = 0;
  bool valid = false;
  bool invariant = false;
};

struct MemoryAccess {
  MemoryAccessKind kind;
  mlir::Value base;
  mlir::Type elementType;

  llvm::SmallVector<mlir::Value, 4> indices;

  // Static strides in elements. An empty layout is valid for a scalar.
  std::optional<llvm::SmallVector<int64_t, 4>> layoutStrides;

  [[nodiscard]] std::optional<int64_t> computePhysicalStride(
      llvm::ArrayRef<std::optional<int64_t>> dimensionStrides) const;
};

struct MemoryAccessInfo {
  MemoryAccessKind kind;

  unsigned rank = 0;
  mlir::Value memref;
  std::vector<mlir::Value> indexValues;
  bool usesInductionVariable = false;
  bool directInductionVariable = false;
  bool unitStride = false;

  std::vector<LinearIndexExpr> indices;

  std::vector<std::optional<int64_t>> dimensionStrides;
  std::optional<int64_t> physicalStride;
  std::optional<unsigned> elementBitWidth;
};

[[nodiscard]]
std::optional<MemoryAccess> extractMemoryAccess(mlir::Operation *op);

} // namespace mopt
