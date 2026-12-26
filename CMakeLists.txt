cmake_minimum_required(VERSION 3.22)

project(cc1 VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

option(CC1_ENABLE_WARNINGS "Enable extra compiler warnings" ON)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CC1_INCLUDE_DIRS
  ${PROJECT_SOURCE_DIR}/include
)

add_library(cc1_project_options INTERFACE)
target_compile_features(cc1_project_options INTERFACE cxx_std_17)

add_library(cc1_warnings INTERFACE)
if(CC1_ENABLE_WARNINGS)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(cc1_warnings INTERFACE -Wall -Wextra -Wpedantic)
  elseif(MSVC)
    target_compile_options(cc1_warnings INTERFACE /W4 /permissive-)
  endif()
endif()

function(cc1_add_module target)
  add_library(${target} STATIC ${ARGN})
  target_include_directories(${target}
    PUBLIC
      ${CC1_INCLUDE_DIRS}
  )
  target_link_libraries(${target}
    PUBLIC cc1_project_options
    PRIVATE cc1_warnings
  )
endfunction()

cc1_add_module(cc1_basic
  lib/Basic/Diagnostic.cpp
  lib/Basic/DiagnosticIDs.cpp
  lib/Basic/WarningOptions.cpp
  lib/Basic/SourceManager.cpp
  lib/Basic/TargetInfo.cpp
)
cc1_add_module(cc1_ast
  lib/AST/Type.cpp
  lib/AST/TypeLayout.cpp
  lib/AST/RecordDecl.cpp
  lib/AST/ASTDump.cpp
  lib/AST/ConstantExpr.cpp
  lib/AST/AddressConstant.cpp
)
target_link_libraries(cc1_ast PUBLIC cc1_basic)

cc1_add_module(cc1_lex
  lib/Lex/Lexer.cpp
  lib/Lex/Token.cpp
  lib/Lex/Preprocessor.cpp
  lib/Lex/PPExpression.cpp
)
target_link_libraries(cc1_lex PUBLIC cc1_basic)

cc1_add_module(cc1_parse
  lib/Parse/Parser.cpp
  lib/Parse/ParseDecl.cpp
  lib/Parse/ParseRecord.cpp
  lib/Parse/ParseInit.cpp
  lib/Parse/ParseStmt.cpp
  lib/Parse/ParseExpr.cpp
  lib/Parse/ParsePragma.cpp
)
target_link_libraries(cc1_parse PUBLIC cc1_ast cc1_lex)

cc1_add_module(cc1_sema
  lib/Sema/Sema.cpp
  lib/Sema/SemaDecl.cpp
  lib/Sema/SemaConstant.cpp
  lib/Sema/SemaRecord.cpp
  lib/Sema/SemaInit.cpp
  lib/Sema/SemaStmt.cpp
  lib/Sema/SemaSwitch.cpp
  lib/Sema/SemaPragma.cpp
  lib/Sema/SemaExpr.cpp
  lib/Sema/SemaConversions.cpp
  lib/Sema/SemaDiagnostics.cpp
)
target_link_libraries(cc1_sema PUBLIC cc1_ast)

cc1_add_module(cc1_codegen_analysis
  lib/CodeGen/LocalStorageAnalysis.cpp
  lib/CodeGen/LoopAnalysis.cpp
)
target_link_libraries(cc1_codegen_analysis PUBLIC cc1_ast)

cc1_add_module(cc1_frontend
  lib/Frontend/CompilerInvocation.cpp
  lib/Frontend/CompilerInstance.cpp
  lib/Frontend/SystemHeaders.cpp
)
if(APPLE)
  set(CC1_MACOS_SDK "${CMAKE_OSX_SYSROOT}")
  if(NOT IS_DIRECTORY "${CC1_MACOS_SDK}")
    execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
      OUTPUT_VARIABLE CC1_MACOS_SDK OUTPUT_STRIP_TRAILING_WHITESPACE)
  endif()
  execute_process(COMMAND xcrun --sdk macosx clang -print-resource-dir
    OUTPUT_VARIABLE CC1_CLANG_RESOURCES OUTPUT_STRIP_TRAILING_WHITESPACE)
  target_compile_definitions(cc1_basic PRIVATE CC1_MACOS_SDK="${CC1_MACOS_SDK}")
  target_compile_definitions(cc1_frontend PRIVATE
    CC1_CLANG_RESOURCES="${CC1_CLANG_RESOURCES}")
endif()
target_link_libraries(cc1_frontend
  PUBLIC cc1_ast
  PRIVATE cc1_parse cc1_sema
)

add_executable(cc1
  tools/cc1/main.cpp
)
target_link_libraries(cc1
  PRIVATE
    cc1_frontend
    cc1_project_options
    cc1_warnings
)
option(CC1_ENABLE_MLIR "Enable MLIR code generation" OFF)
include(CMakeDependentOption)
cmake_dependent_option(CC1_ENABLE_MOPT
  "Enable MOpt target-aware MLIR analyses and tools" ON "CC1_ENABLE_MLIR" OFF)

if(CC1_ENABLE_MLIR)
  enable_language(C)
  find_package(MLIR REQUIRED CONFIG)
  list(APPEND CMAKE_MODULE_PATH
    "${LLVM_CMAKE_DIR}"
    "${MLIR_CMAKE_DIR}"
  )

  include(TableGen)
  include(AddLLVM)
  include(AddMLIR)
  set(TENSORIUM_SOURCE_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/include")
  set(TENSORIUM_BINARY_INCLUDE_DIR "${PROJECT_BINARY_DIR}/include")

  add_subdirectory(include/tensorium)
  add_subdirectory(lib/tensorium)
  if(CC1_ENABLE_MOPT)
    add_subdirectory(lib/mopt)
    add_subdirectory(tools/mopt)
  endif()
  add_subdirectory(tools/tensorium-opt)
  cc1_add_module(cc1_codegen
    lib/CodeGen/MLIRGen.cpp
    lib/CodeGen/MLIRGenTypes.cpp
    lib/CodeGen/MLIRGenConversions.cpp
    lib/CodeGen/MLIRGenRecords.cpp
    lib/CodeGen/MLIRGenExpr.cpp
    lib/CodeGen/MLIRGenFloating.cpp
    lib/CodeGen/MLIRGenLiterals.cpp
    lib/CodeGen/MLIRGenInit.cpp
    lib/CodeGen/MLIRGenExprControlFlow.cpp
	lib/CodeGen/MLIRGenBinary.cpp
	lib/CodeGen/MLIRGenControlFlow.cpp
	lib/CodeGen/MLIRGenLoops.cpp
	lib/CodeGen/MLIRGenSwitch.cpp
	lib/CodeGen/MLIRGenFunction.cpp
    lib/CodeGen/MLIRGenStmt.cpp
    lib/CodeGen/MLIRGenMemory.cpp
    lib/CodeGen/MLIRGenGlobals.cpp
  )

  target_include_directories(cc1_codegen SYSTEM PUBLIC
    ${LLVM_INCLUDE_DIRS}
    ${MLIR_INCLUDE_DIRS}
  )

  target_link_libraries(cc1_codegen PUBLIC
    cc1_codegen_analysis
    MLIRIR
    MLIRArithDialect
    MLIRFuncDialect
    tensorium_ir
    MLIRControlFlowDialect
    MLIRSCFDialect
  )

  target_link_libraries(cc1_frontend PRIVATE cc1_codegen MLIRPass MLIRTransforms)
  target_compile_definitions(cc1_frontend PRIVATE CC1_ENABLE_MLIR=1)
  add_subdirectory(lib/Driver)
  target_link_libraries(cc1 PRIVATE cc1_driver)
  target_compile_definitions(cc1 PRIVATE CC1_HAS_NATIVE_DRIVER=1)
  add_dependencies(cc1 tensorium-opt)
  add_subdirectory(tools/tensoriumcc)
endif()
if(BUILD_TESTING AND EXISTS ${PROJECT_SOURCE_DIR}/Tests/CMakeLists.txt)
  add_subdirectory(Tests)
endif()
