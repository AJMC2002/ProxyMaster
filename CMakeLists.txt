cmake_minimum_required(VERSION 3.13)

project(magicseteditor VERSION 2.10.0)

add_definitions(-DUNOFFICIAL_BUILD)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

find_package(wxWidgets 3.3.3 CONFIG QUIET COMPONENTS core base net)
if(NOT wxWidgets_FOUND)
  find_package(wxWidgets 3.3.3 MODULE REQUIRED COMPONENTS core base net)
endif()
find_package(Boost REQUIRED COMPONENTS regex)

find_package(PkgConfig)

# find hunspell
pkg_check_modules(HUNSPELL hunspell)
if( NOT HUNSPELL_FOUND )
	message("-- Cannot find Hunspell via pkg-config, checking directly...")
	find_path(HUNSPELL_INCLUDE_DIRS hunspell.hxx)
	message("-- HUNSPELL_INCLUDE_DIRS = ${HUNSPELL_INCLUDE_DIRS}")
	find_library(HUNSPELL_LIBRARIES NAMES hunspell libhunspell)
	message("-- HUNSPELL_LIBRARIES = ${HUNSPELL_LIBRARIES}")
	if ( ${HUNSPELL_INCLUDE_DIRS} STREQUAL "HUNSPELL_INCLUDE_DIRS-NOTFOUND" )
		message(FATAL_ERROR "Hunspell cannot be found")
	else()
		message("-- Found Hunspell at ${HUNSPELL_LIBRARIES}")
	endif()
endif()

# You will most likely get a message about being unable to open hunspell-1.7.lib because pkgconf forgets to add the actual path to HUNSPELL_LIBRARIES.
# If so, uncomment the below line and point it to the correct vcpkg root folder/library. (For debug builds, add "debug\\" just before "lib\\")
#set(HUNSPELL_LIBRARIES "C:\\PATH\\TO\\ROOT\\vcpkg\\installed\\${VCPKG_TARGET_TRIPLET}\\lib\\hunspell-1.7.lib")

include_directories("${PROJECT_BINARY_DIR}/src")
include_directories("${PROJECT_SOURCE_DIR}/src")
include_directories(${Boost_INCLUDE_DIRS})
include_directories(${HUNSPELL_INCLUDE_DIRS})

# Magic Set Editor executable

add_executable(magicseteditor WIN32)
target_link_libraries(${PROJECT_NAME} PRIVATE wxWidgets::wxWidgets ${Boost_LIBRARIES} ${HUNSPELL_LIBRARIES})

# Fonts that are not installed on the system, see src/data/font.cpp, and the font of the theme, see src/gui/util.cpp
if(UNIX AND NOT APPLE)
  pkg_check_modules(PANGO REQUIRED IMPORTED_TARGET pangocairo pangoft2)
  pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)
  target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::PANGO PkgConfig::GTK3)
endif()

file(GLOB_RECURSE sources src/*.cpp)
list(FILTER sources EXCLUDE REGEX win32_cli_wrapper.cpp)
target_sources(magicseteditor PRIVATE ${sources})
target_precompile_headers(magicseteditor PRIVATE src/util/prec.hpp)

configure_file(src/config.hpp.in src/config.hpp)

# resource file

target_sources(magicseteditor PRIVATE resource/win32_res.rc)

# Halian trying Mac stuff

if(BUILD_APPLE_BUNDLE)
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY
    "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/PlugIns")
  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
  set_target_properties(
  "magicseteditor"
    PROPERTIES
    MACOSX_BUNDLE_NAME                             "magicseteditor"
    MACOSX_BUNDLE_VERSION                          "${PROJECT_VERSION}"
    MACOSX_BUNDLE_GUI_IDENTIFIER                   "org.magicseteditor.gui"
    MACOSX_BUNDLE_ICON_FILE                        "mse.icns"
    MACOSX_BUNDLE_INFO_PLIST                       "MacOSXBundleInfo.plist.in"
    MACOSX_BUNDLE                                  "TRUE"
    # MACHO_COMPATIBILITY_VERSION                  "12.0.0"
    RESOURCE                                       "${RESOURCE_FILES}"
    XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY             ""
    XCODE_ATTRIBUTE_CODE_SIGNING_REQUIRED          NO
    XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT       dwarf
    XCODE_ATTRIBUTE_GCC_INLINES_ARE_PRIVATE_EXTERN YES
    XCODE_ATTRIBUTE_CLANG_LINK_OBJC_RUNTIME        NO
  )
  add_custom_command(
    TARGET "magicseteditor"
    POST_BUILD
    COMMAND dylibbundler ARGS -od -ns -b -x "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/MacOS/magicseteditor" -d "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/libs"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Changing library search path from absolute to relative…"
  )
  add_custom_command(
    TARGET "magicseteditor"
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/Resources"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/mse.icns" "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/Resources/mse.icns"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/mse-set.icns" "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/Resources/mse-set.icns"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Copying icons…"
  )
  add_custom_command(
    TARGET "magicseteditor"
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/SharedSupport"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${PROJECT_SOURCE_DIR}/resource" "${CMAKE_BINARY_DIR}/magicseteditor.app/Contents/SharedSupport/resource"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Copying application resources…"
  )
  add_custom_command(
    TARGET "magicseteditor"
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -DBUNDLE_PATH="${CMAKE_BINARY_DIR}/magicseteditor.app" -P "${PROJECT_SOURCE_DIR}/cmake/SignAppleBundle.cmake"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Ad-hoc signing application bundle…"
  )
endif()

# magicseteditor.com: wrapper to enable command line executable on windows

if(WIN32)
  add_executable(magicseteditor-cli)
  target_sources(magicseteditor-cli PRIVATE src/cli/win32_cli_wrapper.cpp)
  add_custom_command(TARGET magicseteditor-cli POST_BUILD COMMAND
    ${CMAKE_COMMAND} -E copy "${PROJECT_BINARY_DIR}/magicseteditor-cli.exe" "${PROJECT_BINARY_DIR}/magicseteditor.com"
  )
endif()

# Magic Set Editor Updater executable
# This replaces the program with a downloaded Windows build, so it is of no use on Linux

if(WIN32 OR APPLE)
  add_executable(magicseteditor-updater WIN32)
  target_link_libraries(magicseteditor-updater PRIVATE wxWidgets::wxWidgets)
  target_sources(magicseteditor-updater PRIVATE src_updater/main.cpp src_updater/win32_res.rc src_updater/updater.ico)
endif()

# warnings
if(CMAKE_COMPILER_IS_GNUCC OR CMAKE_COMPILER_IS_GNUCXX)
  # Update if necessary
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wsuggest-override -Wstrict-null-sentinel -Wno-comment -Wno-unused-parameter")
endif()

# visual studio debugger
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT magicseteditor)

# Static linking on windows
if (${VCPKG_TARGET_TRIPLET} MATCHES ".*-static")
  message("Static linking")
  set(CompilerFlags CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_DEBUG CMAKE_CXX_FLAGS_RELEASE CMAKE_CXX_FLAGS_RELWITHDEBINFO CMAKE_C_FLAGS CMAKE_C_FLAGS_DEBUG CMAKE_C_FLAGS_RELEASE)
  foreach(CompilerFlag ${CompilerFlags})
    string(REPLACE "/MD" "/MT" ${CompilerFlag} "${${CompilerFlag}}")
  endforeach()
  set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /GL")
  set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} /GL")
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} /LTCG")
  # Defines
  add_definitions(-DSTATIC)
  add_definitions(-DHUNSPELL_STATIC)
endif()

# Installation (Linux and other freedesktop.org systems)
# The target is still called magicseteditor, to make it easier to merge changes from upstream.
# wxStandardPaths looks for the data in <prefix>/share/proxymaster, based on the location of the executable
# and the application name set in src/main.cpp.
if(UNIX AND NOT APPLE)
  include(GNUInstallDirs)
  set_target_properties(magicseteditor PROPERTIES OUTPUT_NAME proxymaster)
  set(MSE_DATA_DIR "${CMAKE_INSTALL_DATADIR}/proxymaster")
  install(TARGETS magicseteditor RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  install(DIRECTORY resource data DESTINATION "${MSE_DATA_DIR}"
    PATTERN "readme" EXCLUDE
    PATTERN "*.rc" EXCLUDE
    PATTERN "expected_locale_keys" EXCLUDE)
  install(FILES packaging/linux/proxymaster.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
  install(FILES packaging/linux/proxymaster.xml DESTINATION "${CMAKE_INSTALL_DATADIR}/mime/packages")
  install(DIRECTORY packaging/linux/icons/ DESTINATION "${CMAKE_INSTALL_DATADIR}/icons")
  install(FILES COPYING DESTINATION "${CMAKE_INSTALL_DOCDIR}")
endif()

# Code checks
include(cmake/Lint.cmake)

# Test suite
include(test/tests.cmake)

# Debug Message
message("-- Does this have a full path? If not, and it's just a file name, it's broken: ${HUNSPELL_LIBRARIES}")
