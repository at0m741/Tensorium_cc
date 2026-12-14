#include "cc1/AST/TypeLayout.hpp"
#include "cc1/AST/AST.hpp"
#include "cc1/AST/Type.hpp"
#include "cc1/Basic/TargetInfo.hpp"
#include <algorithm>
#include <limits>
#include <unordered_map>

namespace {
class LayoutBuilder {
  const TargetInfo &target;
  const std::uint64_t limit;
  // Memoize nested records within one query. A pending entry prevents a
  // malformed recursive definition from recursing indefinitely.
  std::unordered_map<const RecordDecl *, std::optional<TypeLayout>> records;

  bool align(std::uint64_t &size, unsigned alignment) const {
    const auto padding = (alignment - size % alignment) % alignment;
    if (padding > limit - size)
      return false;
    size += padding;
    return true;
  }

  std::optional<TypeLayout> recordLayout(const Type &type,
                                         bool collectOffsets) {
    auto *record = type.getRecordDecl();
    if (!record || !record->isComplete())
      return std::nullopt;
    auto [entry, inserted] = records.try_emplace(record);
    if (!inserted)
      return entry->second;
    auto &cached = entry->second;
    TypeLayout result;
    if (collectOffsets)
      result.fieldOffsets.reserve(record->getFields().size());
    for (auto *field : record->getFields()) {
      auto member = layout(*field->type, false);
      if (!member)
        return std::nullopt;
      result.alignment = std::max(result.alignment, member->alignment);
      if (type.isUnion()) {
        if (collectOffsets)
          result.fieldOffsets.push_back(0);
        result.size = std::max(result.size, member->size);
        continue;
      }
      if (!align(result.size, member->alignment) ||
          member->size > limit - result.size)
        return std::nullopt;
      if (collectOffsets)
        result.fieldOffsets.push_back(result.size);
      result.size += member->size;
    }
    if (!align(result.size, result.alignment))
      return std::nullopt;
    // Only the outermost record needs offsets. Parents use size and alignment.
    cached = TypeLayout{result.size, result.alignment, {}};
    return result;
  }

  TypeLayout scalar(int bytes) const {
    return {static_cast<std::uint64_t>(bytes),
            static_cast<unsigned>(std::min(bytes, target.maxAlign)),
            {}};
  }

public:
  explicit LayoutBuilder(const TargetInfo &target)
      : target(target), limit(target.sizeofPointer == 4
                                  ? std::numeric_limits<std::uint32_t>::max()
                                  : std::numeric_limits<std::uint64_t>::max()) {
  }

  std::optional<TypeLayout> layout(const Type &type, bool collectOffsets) {
    switch (type.kind) {
    case Type::BOOL:
    case Type::CHAR:
    case Type::SCHAR:
    case Type::UCHAR:
      return scalar(1);
    case Type::SHORT:
    case Type::USHORT:
      return scalar(target.sizeofShort);
    case Type::ENUM:
      if (!type.isComplete())
        return std::nullopt;
      [[fallthrough]];
    case Type::INT:
    case Type::UINT:
      return scalar(target.sizeofInt);
    case Type::LONG:
    case Type::ULONG:
      return scalar(target.sizeofLong);
    case Type::LONGLONG:
    case Type::ULONGLONG:
      return scalar(target.sizeofLonglong);
    case Type::FLOAT:
      return scalar(target.sizeofFloat);
    case Type::DOUBLE:
      return scalar(target.sizeofDouble);
    case Type::LONGDOUBLE:
      return scalar(target.sizeofLongDouble);
    case Type::POINTER:
      return scalar(target.sizeofPointer);
    case Type::ARRAY: {
      if (!type.elemType || type.arraySize <= 0)
        return std::nullopt;
      auto element = layout(*type.elemType, false);
      if (!element || element->size > limit / type.arraySize)
        return std::nullopt;
      return TypeLayout{element->size * type.arraySize, element->alignment, {}};
    }
    case Type::STRUCT:
    case Type::UNION:
      return recordLayout(type, collectOffsets);
    case Type::TYPEDEF:
      return type.underlying ? layout(*type.underlying, collectOffsets)
                             : std::nullopt;
    case Type::VOID:
    case Type::FUNCTION:
      return std::nullopt;
    }
    return std::nullopt;
  }
};
} // namespace

std::optional<TypeLayout> getTypeLayout(const Type &type,
                                        const TargetInfo &target) {
  return LayoutBuilder(target).layout(type, true);
}
