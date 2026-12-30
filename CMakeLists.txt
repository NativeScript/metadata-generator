cmake_minimum_required(VERSION 3.20)
project(metadata-generator LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# The binary format, for generators with a model of their own: C++17, no RTTI,
# no libclang.
add_library(metagen_format STATIC
  src/binary/BinaryHashtable.cpp
  src/binary/BinaryStringTable.cpp
  src/binary/BinaryWriter.cpp
  src/binary/Describe.cpp
  src/binary/Layout.cpp
  src/binary/MetaFile.cpp
  src/binary/Structures.cpp)
target_compile_features(metagen_format PUBLIC cxx_std_17)
set_target_properties(metagen_format PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(metagen_format PUBLIC include)

option(METAGEN_FORMAT_ONLY "Build only metagen_format" OFF)
if(METAGEN_FORMAT_ONLY)
  return()
endif()

add_library(metagen STATIC
  src/Binary.cpp
  src/Dump.cpp
  src/Exports.cpp
  src/Libclang.cpp
  src/Reader.cpp
  src/Selection.cpp
  src/Typings.cpp)
target_compile_features(metagen PUBLIC cxx_std_20)
set_target_properties(metagen PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(metagen PUBLIC include)
target_include_directories(metagen SYSTEM PUBLIC
  third_party/clang-c-18.1.1)
target_link_libraries(metagen PUBLIC metagen_format PRIVATE ${CMAKE_DL_LIBS})
# Without it Windows expects to link libclang's import library.
target_compile_definitions(metagen PUBLIC CINDEX_NO_EXPORTS)
foreach(library IN ITEMS metagen metagen_format)
  if(MSVC)
    target_compile_options(${library} PRIVATE /W4)
  else()
    target_compile_options(${library} PRIVATE -Wall -Wextra)
  endif()
endforeach()

# For an embedder that links its own libclang and calls Libclang::useLinked().
add_library(metagen_linked_libclang STATIC EXCLUDE_FROM_ALL
  src/LibclangLinked.cpp)
target_link_libraries(metagen_linked_libclang PUBLIC metagen)

if(PROJECT_IS_TOP_LEVEL OR CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  add_executable(metadata-generator src/main.cpp)
  target_link_libraries(metadata-generator PRIVATE metagen)
  if(MINGW)
    target_link_options(metadata-generator PRIVATE -municode)
  endif()

  enable_testing()
  add_subdirectory(tests)
endif()
