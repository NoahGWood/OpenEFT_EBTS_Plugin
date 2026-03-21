file(GLOB_RECURSE TEST_SOURCES
  *.cpp
)
message("BUILDING TEST FILES: ${TEST_SOURCES}")
add_executable(openeft-ebts-plugin_tests ${TEST_SOURCES})
target_include_directories(openeft-ebts-plugin_tests PRIVATE
  include
  ${CMAKE_SOURCE_DIR}/vendor/NTest/include
  ${CMAKE_SOURCE_DIR}/vendor/NTest/vendor/NCLI/include  
)
target_link_libraries(openeft-ebts-plugin_tests PRIVATE
  openeft-ebts-plugin
  nxsd
  IEPForge
  nnist
)
target_compile_definitions(openeft-ebts-plugin_tests PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME openeft-ebts-plugin_tests COMMAND openeft-ebts-plugin_tests)