# Runs the command after --
# git-clang-format returns 1 when it has formatted something, that is not an error

set(command)
set(found FALSE)
math(EXPR last "${CMAKE_ARGC} - 1")
foreach(i RANGE ${last})
  if(found)
    list(APPEND command "${CMAKE_ARGV${i}}")
  elseif("${CMAKE_ARGV${i}}" STREQUAL "--")
    set(found TRUE)
  endif()
endforeach()

execute_process(COMMAND ${command} RESULT_VARIABLE result)
if(NOT result MATCHES "^[01]$")
  message(FATAL_ERROR "Formatting failed: ${result}")
endif()
