#include "SystemHeaders.hpp"
#include <filesystem>

SystemHeaders getSystemHeaders(const CompilerInvocation &invocation,
                               const TargetInfo &target) {
  SystemHeaders headers{invocation.systemIncludeDirs, {}};
#ifdef CC1_CLANG_RESOURCES
  if (target.arch == TargetInfo::AARCH64) {
    // Select the SDK's ANSI declarations. CC1 does not implement the full
    // Darwin extensions and must not advertise Clang or GCC compatibility.
    headers.predefines = R"(
#define __APPLE__ 1
#define __MACH__ 1
#define __aarch64__ 1
#define __arm64__ 1
#define __LP64__ 1
#define _LP64 1
#define __LITTLE_ENDIAN__ 1
#define __STRICT_ANSI__ 1
#define _ANSI_SOURCE 1
#define __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ 130000
#define __has_feature(x) 0
#define __has_extension(x) 0
#define __has_builtin(x) 0
#define __has_attribute(x) 0
#define __SIZE_TYPE__ long unsigned int
#define __PTRDIFF_TYPE__ long int
#define __WCHAR_TYPE__ int
#define __INTMAX_TYPE__ long int
#define __UINTMAX_TYPE__ long unsigned int
)";
  }
#endif
  if (invocation.noStdInc)
    return headers;
  const auto root =
      invocation.sysroot.empty() ? target.defaultSysroot() : invocation.sysroot;
  if (!root.empty())
    headers.directories.push_back(
        (std::filesystem::path(root) / "usr/include").string());
#ifdef CC1_CLANG_RESOURCES
  // The SDK supplies stddef.h, stdint.h and limits.h. Use compiler resource
  // headers for compiler-owned facilities such as stdbool.h.
  if (target.arch == TargetInfo::AARCH64 && *CC1_CLANG_RESOURCES)
    headers.directories.emplace_back(CC1_CLANG_RESOURCES "/include");
#endif
  return headers;
}
