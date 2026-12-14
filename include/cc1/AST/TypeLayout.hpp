#pragma once
#include <cstdint>
#include <optional>
#include <vector>

struct TargetInfo;
struct Type;

// All quantities are in target bytes. Size includes trailing padding and is
// also the stride of consecutive array elements.
struct TypeLayout {
  std::uint64_t size = 0;
  unsigned alignment = 1;
  // Indexed by FieldDecl::getIndex() for records, empty for other types.
  std::vector<std::uint64_t> fieldOffsets;
};

// Incomplete types, non-objects and sizes outside target size_t have no layout.
std::optional<TypeLayout> getTypeLayout(const Type &type,
                                        const TargetInfo &target);
