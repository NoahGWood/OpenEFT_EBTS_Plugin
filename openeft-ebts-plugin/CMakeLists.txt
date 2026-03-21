file(GLOB_RECURSE SOURCES src/*.cpp)
add_library(openeft-ebts-plugin
    ${SOURCES}
    # ${CMAKE_SOURCE_DIR}/vendor/
)
target_include_directories(openeft-ebts-plugin PUBLIC
    include/
    ${CMAKE_SOURCE_DIR}/vendor/yaml/include
)
target_link_libraries(openeft-ebts-plugin PRIVATE 
  nxsd
  IEPForge
  nnist
  yaml-cpp
)

if(openeft-ebts-plugin_BUILD_TESTS)
    add_subdirectory(tests)
endif()