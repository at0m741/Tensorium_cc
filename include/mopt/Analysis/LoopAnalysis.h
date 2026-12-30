#pragma once

#include "mopt/Analysis/MemoryAccess.h"
#include "mopt/Analysis/ReductionAnalysis.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace mopt {

enum class DependenceKind { RAW, WAR, WAW, Unknown };

enum class DependenceCertainty { Proven, May };

struct DependenceInfo {
  unsigned sourceAccess = 0;
  unsigned targetAccess = 0;
  DependenceKind kind = DependenceKind::Unknown;
  DependenceCertainty certainty = DependenceCertainty::May;
  bool loopCarried = false;
  std::optional<int64_t> distance;
};

enum class LegalityState { Legal, Illegal, Unknown };

enum class LegalityReason {
  LoopCarriedDependence,
  UnknownMemoryDependence,
  UnknownMemoryEffect,
  FloatingPointReductionRequiresReassociation
};

struct LegalityInfo {
  LegalityState vectorization = LegalityState::Legal;
  LegalityState parallelization = LegalityState::Legal;
  std::vector<LegalityReason> reasons;
};

struct LoopInfo {
  std::optional<int64_t> lowerBound;
  std::optional<int64_t> upperBound;
  std::optional<int64_t> step;
  std::optional<int64_t> tripCount;

  unsigned depth = 0;
  bool hasParent = false;

  unsigned loads = 0;
  unsigned stores = 0;
  unsigned arithmeticOps = 0;
  unsigned directIVLoads = 0;
  unsigned directIVStores = 0;

  std::vector<MemoryAccessInfo> memoryAccesses;
  std::vector<ReductionInfo> reductions;

  bool hasUnknownMemoryEffects = false;
  bool allMemoryAccessesUnitStride = false;
  std::vector<DependenceInfo> dependences;
  LegalityInfo legality;
};

// Analyze an SCF loop without mutating IR or producing a report.
// Returned MLIR values remain valid only while the source IR exists.
LoopInfo analyzeLoop(mlir::scf::ForOp loop);

} // namespace mopt
