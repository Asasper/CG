add_executable(cg_tests "${CMAKE_CURRENT_LIST_DIR}/../SourceFiles/cg/tests/test_cg.cpp")
target_compile_features(cg_tests PRIVATE cxx_std_20)
set_target_properties(cg_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/cg-tests/$<CONFIG>")
