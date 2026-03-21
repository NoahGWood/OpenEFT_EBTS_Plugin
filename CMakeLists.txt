cmake_minimum_required(VERSION 3.16)
project(openeft-ebts-plugin LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
enable_language(C)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(openeft-ebts-plugin_BUILD_TESTS ON)

# Depends on NNIST
add_subdirectory(vendor/NNIST)
# Depends on TinyXML
add_subdirectory(vendor/tinyxml2)
# Depends on NXSD
add_subdirectory(vendor/NXSD/nxsd)
# Depends on IEPDForge
add_subdirectory(vendor/IEPForge/IEPForge)
# Depends on YAML
add_subdirectory(vendor/yaml)
# Plugin
add_subdirectory(openeft-ebts-plugin)