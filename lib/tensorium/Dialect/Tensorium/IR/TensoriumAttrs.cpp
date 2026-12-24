#include "tensorium/Dialect/Tensorium/IR/TensoriumAttrs.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/Support/LLVM.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumDialect.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumTypes.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/DialectImplementation.h"
#include "llvm/ADT/TypeSwitch.h"
#include <optional>

#define GET_ATTRDEF_CLASSES
#include "tensorium/Dialect/Tensorium/IR/TensoriumAttrs.cpp.inc"

void tensorium::TensoriumDialect::registerAttributes() {
  addAttributes<
#define GET_ATTRDEF_LIST
#include "tensorium/Dialect/Tensorium/IR/TensoriumAttrs.cpp.inc"
      >();
}

mlir::FailureOr<mlir::Type>
tensorium::GlobalAddressAttr::getPointeeType(mlir::Type root) const {
  auto indices = getIndices();
  if (getByteOffset() < 0 || (getByteOffset() && !getCastType()))
    return mlir::failure();
  if (indices.empty())
    return root;
  if (indices.front() < 0 || indices.front() > 1 ||
      (indices.front() == 1 && (indices.size() > 1 || getByteOffset())))
    return mlir::failure();
  for (size_t i = 1; i < indices.size(); ++i) {
    auto array = mlir::dyn_cast<ArrayType>(root);
    if (!array || indices[i] < 0 ||
        static_cast<uint64_t>(indices[i]) > array.getSize() ||
        (static_cast<uint64_t>(indices[i]) == array.getSize() &&
         (i + 1 < indices.size() || getByteOffset())))
      return mlir::failure();
    root = array.getElementType();
  }
  return root;
}

mlir::LogicalResult tensorium::VectorizeAttr::verify(
    llvm::function_ref<mlir::InFlightDiagnostic()> emitError,
    std::optional<int64_t> width) {

  if (width && *width <= 0)
    return emitError() << "vectorization width must be positive";

  return mlir::success();
}
