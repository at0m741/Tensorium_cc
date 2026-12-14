#pragma once
#include "mlir/IR/Types.h"
#include "llvm/ADT/DenseMap.h"

namespace mlir {
class LLVMTypeConverter;
class ModuleOp;
} // namespace mlir

namespace tensorium::detail {
struct RecordStorage {
  mlir::Type type;
  bool isUnion = false;
};
using RecordMap = llvm::DenseMap<mlir::Type, RecordStorage>;

mlir::LogicalResult prepareRecordStorage(mlir::ModuleOp module,
                                         mlir::LLVMTypeConverter &converter,
                                         RecordMap &records);
} // namespace tensorium::detail
