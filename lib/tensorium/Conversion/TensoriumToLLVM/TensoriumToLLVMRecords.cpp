#include "TensoriumToLLVMRecords.h"
#include "mlir/Conversion/LLVMCommon/TypeConverter.h"
#include "mlir/Dialect/LLVMIR/LLVMTypes.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Target/LLVMIR/TypeToLLVM.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "llvm/IR/DataLayout.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/Support/MathExtras.h"

namespace tensorium::detail {
namespace {
// Resolve by-value dependencies before dialect conversion can erase symbols.
// Pointers lower to opaque LLVM pointers and never require the pointee body.
class RecordBuilder {
  mlir::LLVMTypeConverter &converter;
  RecordMap &records;
  llvm::DenseMap<mlir::Type, RecordDefOp> definitions;
  llvm::LLVMContext context;
  mlir::LLVM::TypeToLLVMIRTranslator translator{context};

  mlir::LogicalResult build(mlir::Type record, RecordDefOp def) {
    auto [entry, inserted] = records.try_emplace(record);
    if (!inserted) {
      if (!entry->second.type)
        return def.emitOpError("recursive record field by value");
      return mlir::success();
    }
    const auto &layout = converter.getDataLayout();
    if (!llvm::isUIntN(layout.getPointerSizeInBits(0), def.getSize()))
      return def.emitOpError("record size exceeds the target pointer width");
    llvm::SmallVector<mlir::Type> fields;
    mlir::Type anchor;
    uint64_t maxAlignment = 0, maxSize = 0;
    for (auto attr : def.getFields()) {
      auto type = mlir::cast<mlir::TypeAttr>(attr).getValue();
      auto element = type;
      uint64_t count = 1;
      while (auto array = mlir::dyn_cast<ArrayType>(element)) {
        if (array.getSize() > def.getSize() / count)
          return def.emitOpError("array field exceeds record size");
        count *= array.getSize();
        element = array.getElementType();
      }
      if (mlir::isa<RecordType>(element)) {
        auto nested = definitions.lookup(element);
        if (!nested)
          return def.emitOpError("missing definition for record field ")
                 << element;
        if (mlir::failed(build(element, nested)))
          return mlir::failure();
      }
      auto item = converter.convertType(element);
      if (!item || !mlir::LLVM::isCompatibleType(item))
        return def.emitOpError("unsupported record field type ") << element;
      auto *native = translator.translateType(item);
      auto stride = layout.getTypeAllocSize(native).getFixedValue();
      if (stride > def.getSize() / count)
        return def.emitOpError("field exceeds record size");
      auto converted = converter.convertType(type);
      if (!converted || !mlir::LLVM::isCompatibleType(converted))
        return def.emitOpError("unsupported record field type ") << type;
      fields.push_back(converted);
      if (def.getIsUnion()) {
        auto alignment = layout.getABITypeAlign(native).value();
        if (alignment > maxAlignment) {
          maxAlignment = alignment;
          anchor = converted;
        }
        maxSize = std::max(maxSize, stride * count);
      }
    }
    if (def.getIsUnion()) {
      // A zero-length array imposes alignment without selecting an active
      // member. The byte array preserves the full union representation.
      fields = {mlir::LLVM::LLVMArrayType::get(anchor, 0),
                mlir::LLVM::LLVMArrayType::get(
                    mlir::IntegerType::get(def.getContext(), 8), maxSize)};
    }
    auto storage =
        mlir::LLVM::LLVMStructType::getLiteral(def.getContext(), fields);
    auto *native =
        llvm::cast<llvm::StructType>(translator.translateType(storage));
    auto *body = layout.getStructLayout(native);
    if (layout.getTypeAllocSize(native).getFixedValue() != def.getSize() ||
        layout.getABITypeAlign(native).value() != def.getAlignment())
      return def.emitOpError(
          "record size or alignment disagrees with llvm.data_layout");
    if (!def.getIsUnion())
      for (auto [index, offset] : llvm::enumerate(def.getOffsets()))
        if (body->getElementOffset(index).getFixedValue() !=
            static_cast<uint64_t>(offset))
          return def.emitOpError(
                     "field offset disagrees with llvm.data_layout at index ")
                 << index;
    records[record] = {storage, def.getIsUnion()};
    return mlir::success();
  }

public:
  RecordBuilder(mlir::LLVMTypeConverter &converter, RecordMap &records)
      : converter(converter), records(records) {}

  mlir::LogicalResult run(mlir::ModuleOp module) {
    for (auto def : module.getOps<RecordDefOp>()) {
      auto name = mlir::FlatSymbolRefAttr::get(def.getSymNameAttr());
      definitions[RecordType::get(module.getContext(), name)] = def;
    }
    for (auto [type, def] : definitions)
      if (mlir::failed(build(type, def)))
        return mlir::failure();
    return mlir::success();
  }
};
} // namespace

mlir::LogicalResult prepareRecordStorage(mlir::ModuleOp module,
                                         mlir::LLVMTypeConverter &converter,
                                         RecordMap &records) {
  if (module.getOps<RecordDefOp>().empty())
    return mlir::success();
  return RecordBuilder(converter, records).run(module);
}
} // namespace tensorium::detail
