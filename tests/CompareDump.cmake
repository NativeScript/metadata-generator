# To accept the output as the new expectation, run ctest with METAGEN_UPDATE=1
# in the environment.
execute_process(
  COMMAND ${generator} dump --libclang ${libclang} --target ${target} ${options}
    --output ${actual} -- -nostdinc -I${headers}
  RESULT_VARIABLE code)
if(NOT code EQUAL 0)
  message(FATAL_ERROR "metadata-generator failed: ${code}")
endif()
if(DEFINED ENV{METAGEN_UPDATE})
  file(COPY_FILE ${actual} ${expected})
endif()

execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${actual} ${expected}
  RESULT_VARIABLE code)
if(NOT code EQUAL 0)
  find_program(git git)
  if(git)
    execute_process(COMMAND ${git} --no-pager diff --no-index
      ${expected} ${actual})
  endif()
  message(FATAL_ERROR "${actual} differs from ${expected}")
endif()
