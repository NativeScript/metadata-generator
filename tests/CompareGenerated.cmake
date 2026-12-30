# To accept the output as the new expectation, run ctest with METAGEN_UPDATE=1
# in the environment.
execute_process(
  COMMAND ${generator} generate --module shared/test --library libtest.so
    --libclang ${libclang} --target ${target} ${options}
    --output ${actual}.bin --typings ${actual}.d.ts --skipped ${actual}.skipped
    -- -nostdinc -I${headers}
  RESULT_VARIABLE code)
if(NOT code EQUAL 0)
  message(FATAL_ERROR "metadata-generator generate failed: ${code}")
endif()
execute_process(COMMAND ${generator} describe ${actual}.bin
  OUTPUT_FILE ${actual}.txt RESULT_VARIABLE code)
if(NOT code EQUAL 0)
  message(FATAL_ERROR "metadata-generator describe failed: ${code}")
endif()

find_program(git git)
foreach(extension IN LISTS extensions)
  if(DEFINED ENV{METAGEN_UPDATE})
    file(COPY_FILE ${actual}.${extension} ${expected}.${extension})
  endif()
  execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files
    ${actual}.${extension} ${expected}.${extension} RESULT_VARIABLE code)
  if(NOT code EQUAL 0)
    if(git)
      execute_process(COMMAND ${git} --no-pager diff --no-index
        ${expected}.${extension} ${actual}.${extension})
    endif()
    message(FATAL_ERROR
      "${actual}.${extension} differs from ${expected}.${extension}")
  endif()
endforeach()
