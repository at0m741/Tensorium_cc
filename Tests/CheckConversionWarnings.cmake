cmake_minimum_required(VERSION 3.22)

foreach(ACTION IN ITEMS -fsyntax-only --dump-sema)
  foreach(MODE IN ITEMS default disabled enabled)
    set(FLAGS)
    if(MODE STREQUAL "disabled")
      list(APPEND FLAGS -Wimplicit-int-conversion -Wno-implicit-int-conversion)
    elseif(MODE STREQUAL "enabled")
      list(APPEND FLAGS -Wno-implicit-int-conversion -Wimplicit-int-conversion)
    endif()
    execute_process(COMMAND "${CC1}" -cc1 ${ACTION} -fno-color-diagnostics
      ${FLAGS} "${SOURCE_DIR}/narrowing.c"
      RESULT_VARIABLE STATUS OUTPUT_VARIABLE OUTPUT ERROR_VARIABLE ERRORS)
    if(NOT STATUS EQUAL 0)
      message(FATAL_ERROR "Warnings blocked ${ACTION}/${MODE}: ${ERRORS}")
    endif()
    if(MODE STREQUAL "disabled")
      if(NOT ERRORS STREQUAL "")
        message(FATAL_ERROR "Disabled warnings produced output: ${ERRORS}")
      endif()
    elseif(NOT ERRORS MATCHES "warning: implicit return conversion" OR
           NOT ERRORS MATCHES "note:.*use a wider return type" OR
           NOT ERRORS MATCHES "narrowing.c:[0-9]+:[0-9]+:")
      message(FATAL_ERROR "Missing located explanatory warning: ${ERRORS}")
    endif()
    if(ACTION STREQUAL "--dump-sema" AND NOT OUTPUT MATCHES "ImplicitCastExpr")
      message(FATAL_ERROR "Warnings changed typed AST generation")
    endif()
  endforeach()
endforeach()

# Parse-only and preprocessing actions do not run semantic conversion checks.
foreach(ACTION IN ITEMS --dump-ast -E)
  execute_process(COMMAND "${CC1}" -cc1 ${ACTION} -fno-color-diagnostics
    "${SOURCE_DIR}/narrowing.c"
    RESULT_VARIABLE STATUS OUTPUT_VARIABLE OUTPUT ERROR_VARIABLE ERRORS)
  if(NOT STATUS EQUAL 0 OR NOT ERRORS STREQUAL "")
    message(FATAL_ERROR "${ACTION} produced semantic warnings: ${ERRORS}")
  endif()
endforeach()
