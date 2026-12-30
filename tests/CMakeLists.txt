set(METAGEN_LIBCLANG "" CACHE FILEPATH
  "The libclang to test with. Empty: download the pinned one.")
set(libclang "${METAGEN_LIBCLANG}")
if(NOT libclang)
  include(${PROJECT_SOURCE_DIR}/cmake/FetchLibclang.cmake)
  metagen_fetch_libclang(libclang)
endif()

set(headers ${CMAKE_CURRENT_SOURCE_DIR}/headers)

# Compares the dump with expected/<name>.txt. The headers include nothing from
# the system, so the result does not depend on the host.
function(add_dump_test name target)
  add_test(NAME dump.${name} COMMAND ${CMAKE_COMMAND}
    -Dgenerator=$<TARGET_FILE:metadata-generator>
    -Dlibclang=${libclang}
    -Dtarget=${target}
    "-Doptions=${ARGN}"
    -Dheaders=${headers}
    -Dactual=${CMAKE_CURRENT_BINARY_DIR}/${name}.txt
    -Dexpected=${CMAKE_CURRENT_SOURCE_DIR}/expected/${name}.txt
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CompareDump.cmake)
endfunction()

foreach(target IN ITEMS
    aarch64-linux-android35
    armv7a-linux-androideabi35
    i686-linux-android35
    x86_64-linux-android35
    arm64-apple-ios18.0
    x86_64-pc-windows-msvc)
  add_dump_test(${target} ${target}
    --header functions.h --header records.h --header constants.h)
endforeach()

set(umbrella --header umbrella/umbrella.h)
add_dump_test(umbrella aarch64-linux-android35 ${umbrella})
add_dump_test(umbrella-folder aarch64-linux-android35
  ${umbrella} --export umbrella/parts/*.h)
add_dump_test(umbrella-tree aarch64-linux-android35
  ${umbrella} --export umbrella/**)

# Compares the metadata, as `describe` prints it, and other outputs with
# expected/generated/<name>.<extension>.
function(add_generate_test name target extensions)
  add_test(NAME generate.${name} COMMAND ${CMAKE_COMMAND}
    -Dgenerator=$<TARGET_FILE:metadata-generator>
    -Dlibclang=${libclang}
    -Dtarget=${target}
    "-Doptions=${ARGN}"
    "-Dextensions=${extensions}"
    -Dheaders=${headers}
    -Dactual=${CMAKE_CURRENT_BINARY_DIR}/generated.${name}
    -Dexpected=${CMAKE_CURRENT_SOURCE_DIR}/expected/generated/${name}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CompareGenerated.cmake)
endfunction()

foreach(target IN ITEMS
    armv7a-linux-androideabi35
    i686-linux-android35
    arm64-apple-ios18.0
    x86_64-pc-windows-msvc)
  add_generate_test(${target} ${target} txt
    --header functions.h --header records.h --header constants.h)
endforeach()
add_generate_test(aarch64-linux-android35 aarch64-linux-android35
  "txt;d.ts;skipped"
  --header functions.h --header records.h --header constants.h)
add_generate_test(names aarch64-linux-android35 "txt;d.ts;skipped"
  --header names.h)

function(add_error_test name message)
  add_test(NAME error.${name}
    COMMAND metadata-generator dump --libclang ${libclang}
      --target aarch64-linux-android35 ${ARGN})
  set_tests_properties(error.${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "${message}")
endfunction()

add_error_test(no-header "--header is missing")
add_error_test(missing-header "'missing.h' file not found"
  --header missing.h)
add_error_test(not-a-library "cannot open|cannot load|no such file"
  --libclang ${CMAKE_CURRENT_BINARY_DIR}/none --header base.h)

add_test(NAME error.no-module
  COMMAND metadata-generator generate --libclang ${libclang}
    --target aarch64-linux-android35 --header base.h)
set_tests_properties(error.no-module PROPERTIES
  PASS_REGULAR_EXPRESSION "--module is missing")

add_executable(metagen_tests tests.cpp formatTests.cpp)
target_link_libraries(metagen_tests PRIVATE metagen)
add_test(NAME unit COMMAND metagen_tests ${libclang} ${headers})
