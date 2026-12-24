#pragma once

#include "llvm/ADT/StringRef.h"
#include "mlir/IR/BuiltinAttributes.h"

#define GET_ATTRDEF_CLASSES
#include "tensorium/Dialect/Tensorium/IR/TensoriumAttrs.h.inc"

namespace tensorium {

inline constexpr llvm::StringLiteral kAnalyzeAttrName =
    "tensorium.analyze";

inline constexpr llvm::StringLiteral kPreserveAttrName =
    "tensorium.preserve";

inline constexpr auto kVectorizeAttrName =
    VectorizeAttr::name;

} // namespace tensorium
