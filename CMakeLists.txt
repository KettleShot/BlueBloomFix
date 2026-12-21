# Builds this mod with the SWML SDK, with the same compiler settings as SWML's community build.
#
#   cmake -B build -A x64
#   cmake --build build --config Release
#
# The mod's id comes from mod.ini. Every .cpp and .c file under src/ is compiled. The finished mod lands in
# build/mod/<id>/ and build/mod/<id>.zip, ready for "Add mod..." in the SWML window.
#
# The SDK is downloaded from github.com/kiVts/swml at SWML_SDK_TAG the first time this configures. To build against a
# local copy instead: cmake -B build -A x64 -DSWML_SDK_DIR=path/to/swml/sdk
cmake_minimum_required(VERSION 3.24)
project(bluebloomfix LANGUAGES C CXX)

set(SWML_SDK_TAG "sdk-v5.1.0" CACHE STRING "SWML SDK release to download (a tag of github.com/kiVts/swml)")
set(SWML_SDK_DIR "" CACHE PATH "A local SWML SDK folder (the sdk folder of kiVts/swml); empty: download SWML_SDK_TAG")

# --- The mod's id, from mod.ini ---------------------------------------------------------------------------------------
function(swml_mod_ini key out)
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/mod.ini" lines REGEX "^[ \t]*${key}[ \t]*=")
  set(value "")
  if(lines)
    list(GET lines 0 line)
    string(REGEX REPLACE "^[ \t]*${key}[ \t]*=[ \t]*" "" value "${line}")
    string(STRIP "${value}" value)
  endif()
  set(${out} "${value}" PARENT_SCOPE)
endfunction()

swml_mod_ini(id MOD_ID)
swml_mod_ini(dll MOD_DLL)
swml_mod_ini(game_data MOD_GAME_DATA)
swml_mod_ini(assets MOD_ASSETS)
if(NOT MOD_ID MATCHES "^[a-z][a-z0-9_]*$" OR MOD_ID STREQUAL "swml")
  message(FATAL_ERROR "mod.ini: id must be lowercase letters, digits and underscores, starting with a letter (got '${MOD_ID}')")
endif()
if(NOT MOD_DLL STREQUAL "${MOD_ID}.dll")
  message(FATAL_ERROR "mod.ini: dll must be ${MOD_ID}.dll (got '${MOD_DLL}')")
endif()

# --- The SDK ----------------------------------------------------------------------------------------------------------
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT MSVC)
  message(FATAL_ERROR "SWML mods are 64-bit Windows DLLs: configure with Visual Studio 2022 and -A x64")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(SWML_SDK_DIR)
  if(NOT EXISTS "${SWML_SDK_DIR}/SwmlMod.cmake")
    message(FATAL_ERROR "SWML_SDK_DIR has no SwmlMod.cmake: ${SWML_SDK_DIR}")
  endif()
  add_subdirectory("${SWML_SDK_DIR}" swml_sdk)
else()
  include(FetchContent)
  FetchContent_Declare(swml
    GIT_REPOSITORY https://github.com/kiVts/swml.git
    GIT_TAG ${SWML_SDK_TAG}
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR sdk)
  FetchContent_MakeAvailable(swml)
endif()
if(NOT TARGET swml_modsdk)
  message(FATAL_ERROR "The SWML SDK didn't set up its libraries (it needs Visual Studio 2022, 64-bit)")
endif()

# --- The mod ----------------------------------------------------------------------------------------------------------
file(GLOB_RECURSE MOD_SOURCES CONFIGURE_DEPENDS LIST_DIRECTORIES false
     "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")
list(SORT MOD_SOURCES)
if(NOT MOD_SOURCES)
  message(FATAL_ERROR "no .cpp or .c files under src/")
endif()
swml_add_mod(${MOD_ID} SOURCES ${MOD_SOURCES})
target_include_directories(${MOD_ID} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
set_target_properties(${MOD_ID} PROPERTIES OUTPUT_NAME ${MOD_ID} C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(${MOD_ID} PRIVATE /Brepro)
target_link_options(${MOD_ID} PRIVATE /Brepro)

# --- The finished mod: build/mod/<id>/ and build/mod/<id>.zip ---------------------------------------------------------
set(MOD_OUT "${CMAKE_BINARY_DIR}/mod/${MOD_ID}")
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/mod")
set(MOD_FILES "$<TARGET_FILE:${MOD_ID}>")
foreach(name mod.ini README.md CHANGELOG.md LICENSE LICENSE.md LICENSE.txt settings.schema.json)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${name}")
    list(APPEND MOD_FILES "${CMAKE_CURRENT_SOURCE_DIR}/${name}")
  endif()
endforeach()
set(MOD_FOLDER_COMMANDS "")
foreach(folder IN ITEMS ${MOD_GAME_DATA} ${MOD_ASSETS})
  if(NOT IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${folder}")
    message(FATAL_ERROR "mod.ini names a folder that doesn't exist: ${folder}")
  endif()
  list(APPEND MOD_FOLDER_COMMANDS
       COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/${folder}" "${MOD_OUT}/${folder}")
endforeach()
add_custom_command(TARGET ${MOD_ID} POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E rm -rf "${MOD_OUT}" "${MOD_OUT}.zip"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${MOD_OUT}"
  COMMAND ${CMAKE_COMMAND} -E copy ${MOD_FILES} "${MOD_OUT}"
  ${MOD_FOLDER_COMMANDS}
  COMMAND ${CMAKE_COMMAND} -E tar cf "${MOD_ID}.zip" --format=zip "${MOD_ID}"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/mod"
  COMMENT "Mod ready: ${MOD_OUT} and ${MOD_OUT}.zip"
  VERBATIM)
