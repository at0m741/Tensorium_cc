cmake_minimum_required(VERSION 3.22)

execute_process(
  COMMAND "${CC1}" -cc1 -fno-color-diagnostics "${MODE}" "${SOURCE}"
  RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE diagnostics
  TIMEOUT 4)
if(NOT "${status}" STREQUAL "0" OR NOT "${diagnostics}" STREQUAL "")
  message(FATAL_ERROR "${MODE} failed for ${SOURCE} (${status}):\n${diagnostics}")
endif()

if(CHECK STREQUAL "preprocess")
  set(expected [=[
#pragma tensorium loop analyze
#pragma tensorium loop vectorize ( width = 4 )
for (]=])
elseif(CHECK STREQUAL "ast")
  set(expected [=[
ForStmt
        LoopPragma analyze
        LoopPragma vectorize
          Width
            IntLitExpr 4
        Init]=])
elseif(CHECK STREQUAL "width")
  set(expected [=[
ForStmt
        LoopPragma analyze
        LoopPragma vectorize width=32
          Width
            [int, rvalue] BinaryExpr *
              [int, rvalue] IdentExpr VECTOR_WIDTH
              [int, rvalue] IntLitExpr 2]=])
elseif(CHECK STREQUAL "scopes")
  # Include every loop so an annotation leaking to the last loop fails the test.
  string(REGEX MATCHALL "ForStmt|LoopPragma [^\n]+" actual "${output}")
  set(expected "ForStmt" "LoopPragma preserve" "LoopPragma vectorize width=4"
               "ForStmt" "LoopPragma analyze" "LoopPragma vectorize"
               "ForStmt")
  if(NOT "${actual}" STREQUAL "${expected}")
    message(FATAL_ERROR "Unexpected loop annotations:\n${output}\nExpected: ${expected}")
  endif()
  return()
else()
  message(FATAL_ERROR "Unknown pragma check '${CHECK}'")
endif()

string(FIND "${output}" "${expected}" position)
if(position EQUAL -1)
  message(FATAL_ERROR "Expected fragment:\n${expected}\nActual ${MODE} output:\n${output}")
endif()
