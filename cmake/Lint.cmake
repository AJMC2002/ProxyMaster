# Targets to check the code with clang-tidy and clang-format:
#   lint          Check all code with clang-tidy, using the checks in .clang-tidy
#   format        Format the lines that differ from FORMAT_BASE with clang-format, using the style in .clang-format
#   format-check  Fail if the format target would change something
# These use the tools on the PATH, "nix develop" has them.

set(FORMAT_BASE "HEAD" CACHE STRING "Commit or branch to compare with, to find the lines to format")

# clang-tidy needs to know how each file is compiled
set_target_properties(magicseteditor PROPERTIES EXPORT_COMPILE_COMMANDS ON)

find_program(CLANG_TIDY clang-tidy)
find_program(RUN_CLANG_TIDY NAMES run-clang-tidy run-clang-tidy.py)
find_program(CLANG_FORMAT clang-format)
find_program(GIT_CLANG_FORMAT git-clang-format)

if(CLANG_TIDY AND RUN_CLANG_TIDY)
  # Each process needs up to 1 GB of memory
  set(LINT_JOBS 6 CACHE STRING "Number of files to check at the same time")
  add_custom_target(lint
    COMMAND "${RUN_CLANG_TIDY}" -quiet -j ${LINT_JOBS} -clang-tidy-binary "${CLANG_TIDY}" -p "${PROJECT_BINARY_DIR}" "${PROJECT_SOURCE_DIR}/src/"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Checking the code with clang-tidy"
    USES_TERMINAL
    VERBATIM
  )
endif()

if(CLANG_FORMAT AND GIT_CLANG_FORMAT)
  set(FORMAT_COMMAND "${GIT_CLANG_FORMAT}" --binary "${CLANG_FORMAT}" --extensions cpp,hpp)
  add_custom_target(format
    COMMAND "${CMAKE_COMMAND}" -P "${PROJECT_SOURCE_DIR}/cmake/Format.cmake" -- ${FORMAT_COMMAND} --force ${FORMAT_BASE}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Formatting the lines that differ from ${FORMAT_BASE}"
    USES_TERMINAL
    VERBATIM
  )
  add_custom_target(format-check
    COMMAND ${FORMAT_COMMAND} --diff ${FORMAT_BASE}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Checking the format of the lines that differ from ${FORMAT_BASE}"
    USES_TERMINAL
    VERBATIM
  )
endif()
