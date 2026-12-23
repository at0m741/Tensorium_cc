add_codegen_analysis_test(cc1_loop_analysis_tests LoopAnalysisTests.cpp)

foreach(group IN ITEMS canonical noncanonical pragmas)
  add_test(NAME loop_analysis_${group} COMMAND cc1_loop_analysis_tests ${group})
  set_tests_properties(loop_analysis_${group} PROPERTIES TIMEOUT 10)
endforeach()
