# driftdomain_generate(<target> DD <file.dd|dir>... | IR <domain.ir.json> [REVISION <revision>] [C_API <prefix>] [TYPESCRIPT]
#                      [PYTHON <module>])
#
# A domain's C++, generated at build time and built: the static library <target> (a struct per entity, an enum class
# per enum, the store with a relation table per ref, the free checks, every rule and check of the domain) and the
# command <target>_check, which prints the findings document of an instance document. Given .dd files, the domain is
# read by the dd command first (the target `dd` when built alongside, else DRIFTDOMAIN_DD); given an IR, it is used
# as it is. The generator is Python (python -m driftdomain.ir, standard library only). Each file opens naming the
# generator, the domain (its paths under the project) and REVISION when given; it is formatted by clang-format when
# DRIFTDOMAIN_CLANG_FORMAT names one (found on the PATH by default), in driftdomain's style.
#
# With C_API, also the domain's C layer (DS-1363): the shared library <target>_c, whose header is <prefix>.h and whose
# only symbols are the functions it declares, each opening with <prefix>_.
#
# With TYPESCRIPT too, the C layer's TypeScript face (DS-1367): the target <target>_typescript gives the folder
# <target>_generated/typescript, whole: <prefix>.js, its types, the module every face shares, and <prefix>.wasm, the C layer
# built by Emscripten's em++ (DRIFTDOMAIN_EMXX, found on the PATH or in $EMSDK), whatever compiler builds the rest.
#
# With PYTHON, also the domain's Python module over that layer (DS-1364), whose prefix is the module's name when C_API
# gives none: the target <target>_python, <module>.abi3.so (<module>.pyd on Windows) and its types <module>.pyi in the folder <target>_python of the
# build. It needs CPython's headers and no other library, and one build serves every CPython from 3.10 on.
get_filename_component(DRIFTDOMAIN_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(DRIFTDOMAIN_ROOT "${DRIFTDOMAIN_ROOT}" CACHE INTERNAL "")
if(EXISTS "${DRIFTDOMAIN_ROOT}/BUILD_INFO")  # installed from the wheel (DS-1365): the root is the package, dd in it
  get_filename_component(packages "${DRIFTDOMAIN_ROOT}/.." ABSOLUTE)
  set(DRIFTDOMAIN_PACKAGES "${packages}" CACHE INTERNAL "")
  set(DRIFTDOMAIN_STYLE "${DRIFTDOMAIN_ROOT}/clang-format" CACHE INTERNAL "")
  set(shipped_dd "${DRIFTDOMAIN_ROOT}/bin/dd${CMAKE_EXECUTABLE_SUFFIX}")
else()
  set(DRIFTDOMAIN_PACKAGES "${DRIFTDOMAIN_ROOT}/src" CACHE INTERNAL "")
  set(DRIFTDOMAIN_STYLE "${DRIFTDOMAIN_ROOT}/.clang-format" CACHE INTERNAL "")
  set(shipped_dd "")
endif()
set(DRIFTDOMAIN_NOTICES "${DRIFTDOMAIN_ROOT}/THIRD_PARTY_NOTICES.md" CACHE INTERNAL "")
set(DRIFTDOMAIN_DD "${shipped_dd}" CACHE FILEPATH "the dd command that reads a domain, when the target dd is not built alongside")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
find_program(DRIFTDOMAIN_CLANG_FORMAT clang-format)
find_program(DRIFTDOMAIN_EMXX em++ HINTS "$ENV{EMSDK}/upstream/emscripten")

function(driftdomain_generate target)
  cmake_parse_arguments(GEN "TYPESCRIPT" "IR;REVISION;C_API;PYTHON" "DD" ${ARGN})
  set(gen "${CMAKE_CURRENT_BINARY_DIR}/${target}_generated")
  set(source "")
  foreach(path ${GEN_DD} ${GEN_IR})
    file(RELATIVE_PATH relative "${PROJECT_SOURCE_DIR}" "${path}")
    if(relative STREQUAL "")  # the project's own folder (DS-1204)
      set(relative ".")
    endif()
    list(APPEND source "${relative}")
  endforeach()
  string(REPLACE ";" " " source "${source}")
  set(options --source "${source}")
  if(GEN_REVISION)
    list(APPEND options --revision "${GEN_REVISION}")
  endif()
  if(GEN_PYTHON AND NOT GEN_C_API)
    set(GEN_C_API "${GEN_PYTHON}")
  endif()
  set(c_files "")
  if(GEN_C_API)
    list(APPEND options --c-api "${GEN_C_API}")
    set(c_files "${gen}/dd_c.cpp" "${gen}/${GEN_C_API}.h")
  endif()
  if(GEN_TYPESCRIPT)
    if(NOT GEN_C_API)
      message(FATAL_ERROR "driftdomain_generate(${target}): TYPESCRIPT is over the C layer: give C_API <prefix>")
    elseif(NOT DRIFTDOMAIN_EMXX)
      message(FATAL_ERROR "driftdomain_generate(${target}): TYPESCRIPT needs Emscripten's em++: source emsdk_env.sh, or set DRIFTDOMAIN_EMXX")
    endif()
    list(APPEND options --typescript)
  endif()
  if(GEN_PYTHON)
    list(APPEND options --python "${GEN_PYTHON}")
    list(APPEND c_files "${gen}/dd_python.cpp" "${gen}/${GEN_PYTHON}.pyi")
  endif()
  if(DRIFTDOMAIN_CLANG_FORMAT)
    list(APPEND options --clang-format "${DRIFTDOMAIN_CLANG_FORMAT}")
  endif()
  if(GEN_DD)
    set(ir "${gen}/domain.ir.json")
    if(TARGET dd)
      set(dd_command "$<TARGET_FILE:dd>")
    else()
      set(dd_command "${DRIFTDOMAIN_DD}")
    endif()
    set(dd_files "")
    foreach(path ${GEN_DD})
      if(IS_DIRECTORY "${path}")
        file(GLOB_RECURSE found CONFIGURE_DEPENDS "${path}/*.dd")
        list(APPEND dd_files ${found})
      else()
        list(APPEND dd_files "${path}")
      endif()
    endforeach()
    add_custom_command(
      OUTPUT "${ir}"
      COMMAND ${CMAKE_COMMAND} "-DDD=${dd_command}" "-DPATHS=${GEN_DD}" "-DOUT=${ir}" -P
              "${DRIFTDOMAIN_ROOT}/cmake/driftdomain_read.cmake"
      DEPENDS ${dd_files} "${DRIFTDOMAIN_ROOT}/cmake/driftdomain_read.cmake" $<$<TARGET_EXISTS:dd>:dd>
      COMMENT "driftdomain: reading ${target}'s domain"
      VERBATIM)
  elseif(GEN_IR)
    set(ir "${GEN_IR}")
  else()
    message(FATAL_ERROR "driftdomain_generate(${target}): give DD <files> or IR <file>")
  endif()

  file(GLOB generator_files "${DRIFTDOMAIN_PACKAGES}/driftdomain/ir/*.py" "${DRIFTDOMAIN_ROOT}/runtime/typescript/*")
  set(stamp "${gen}/generated.stamp")
  # the stamp is the output: the generator leaves a file whose text is the same untouched, so nothing it did not
  # change is compiled again, and the command still runs once per change of its inputs
  add_custom_command(
    OUTPUT "${stamp}"
    BYPRODUCTS "${gen}/dd_store.cpp" "${gen}/dd_store.hpp" "${gen}/dd_check.cpp" ${c_files}
    COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${DRIFTDOMAIN_PACKAGES}" "${Python3_EXECUTABLE}" -m driftdomain.ir
            "${ir}" --out "${gen}" ${options}
    COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
    DEPENDS "${ir}" ${generator_files} "${DRIFTDOMAIN_STYLE}"
    COMMENT "driftdomain: generating ${target}"
    VERBATIM)
  add_custom_target(${target}_generate DEPENDS "${stamp}")

  add_library(${target} STATIC "${gen}/dd_store.cpp")
  add_dependencies(${target} ${target}_generate)
  target_include_directories(${target} PUBLIC "${gen}" "${gen}/include" "${DRIFTDOMAIN_ROOT}/runtime/include")
  target_link_libraries(${target} PUBLIC nlohmann_json::nlohmann_json)
  # the generated structs default their == (C++20), whatever the standard of the project around them
  set_target_properties(${target} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
  # MSVC reads a source as UTF-8 and takes a large domain's object only when told
  set(msvc "")
  if(MSVC)
    set(msvc /utf-8 /permissive- /Zc:__cplusplus /bigobj)
  endif()
  target_compile_options(${target} PRIVATE ${msvc})
  if(MSVC)
    # MSVC's new lambda processor refuses a lambda in the condition of a loop whose range is one ("C2011: class
    # type redefinition"), which a check over members or listed words is; its former one takes them
    target_compile_options(${target} PRIVATE /Zc:lambda-)
  endif()

  if(GEN_C_API)
    set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    add_library(${target}_c SHARED "${gen}/dd_c.cpp")
    add_dependencies(${target}_c ${target}_generate)
    target_include_directories(${target}_c INTERFACE "${gen}")
    target_link_libraries(${target}_c PRIVATE ${target})
    target_compile_options(${target}_c PRIVATE ${msvc})
    if(WIN32)  # a DLL gives what its source says it gives; who calls it needs no word in the header
      string(TOUPPER "${GEN_C_API}" upper)
      target_compile_definitions(${target}_c PRIVATE "${upper}_API=__declspec(dllexport)")
    endif()
    set_target_properties(${target}_c PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_VISIBILITY_PRESET hidden
                                                 VISIBILITY_INLINES_HIDDEN ON)
    if(UNIX AND NOT APPLE)  # the store inside it, and the standard library's templates it was built with, are no one else's
      file(CONFIGURE OUTPUT "${gen}/exports.map" CONTENT "{ global: @GEN_C_API@_*; local: *; };\n" @ONLY)
      target_link_options(${target}_c PRIVATE "LINKER:--version-script=${gen}/exports.map")
      set_target_properties(${target}_c PROPERTIES LINK_DEPENDS "${gen}/exports.map")
    endif()
  endif()

  if(GEN_TYPESCRIPT)
    # for size, with link-time optimisation, as driftcore's placer; the header's functions are what the module exports,
    # and the exceptions the layer keeps inside are WebAssembly's own, so it needs no JavaScript but its face's
    string(TOUPPER "${GEN_C_API}" upper)
    set(json "$<$<TARGET_EXISTS:nlohmann_json::nlohmann_json>:$<TARGET_PROPERTY:nlohmann_json::nlohmann_json,INTERFACE_INCLUDE_DIRECTORIES>>")
    set(flags -Oz -flto -fwasm-exceptions)
    set(objects "")
    foreach(name dd_store dd_c)
      set(object "${gen}/wasm/${name}.o")
      list(APPEND objects "${object}")
      add_custom_command(
        OUTPUT "${object}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${gen}/wasm"
        COMMAND "${DRIFTDOMAIN_EMXX}" -std=c++20 ${flags} -DNDEBUG "-D${upper}_API=__attribute__((used,visibility(\"default\")))"
                "-ffile-prefix-map=${gen}/=" "-ffile-prefix-map=${DRIFTDOMAIN_ROOT}/=" "-I${gen}" "-I${gen}/include"
                "-I${DRIFTDOMAIN_ROOT}/runtime/include" "$<$<BOOL:${json}>:-I$<JOIN:${json},;-I>>" -MD -MF "${object}.d" -MT "${object}"
                -c "${gen}/${name}.cpp" -o "${object}"
        DEPENDS "${stamp}"
        DEPFILE "${object}.d"
        COMMENT "driftdomain: building ${target}'s ${name} as WebAssembly"
        COMMAND_EXPAND_LISTS VERBATIM)
    endforeach()
    set(wasm "${gen}/typescript/${GEN_C_API}.wasm")
    add_custom_command(
      OUTPUT "${wasm}"
      # as much stack as a native program has by default
      COMMAND "${DRIFTDOMAIN_EMXX}" ${flags} ${objects} -sSTANDALONE_WASM=1 --no-entry -sALLOW_MEMORY_GROWTH=1
              -sSTACK_SIZE=8388608 -sEXPORTED_FUNCTIONS=_malloc,_free -o "${wasm}"
      DEPENDS ${objects}
      COMMENT "driftdomain: linking ${GEN_C_API}.wasm"
      VERBATIM)
    add_custom_target(${target}_typescript ALL DEPENDS "${wasm}")
    add_dependencies(${target}_typescript ${target}_generate)
  endif()

  if(GEN_PYTHON)
    find_package(Python3 3.10 COMPONENTS Interpreter Development.Module)
    if(NOT Python3_Development.Module_FOUND)
      message(FATAL_ERROR "driftdomain_generate(${target} PYTHON ${GEN_PYTHON}): ${Python3_EXECUTABLE} has no headers (Python.h) of CPython 3.10 or later, and a Python module needs them")
    endif()
    # the C layer's object is in the module, not beside it: one file to import
    add_library(${target}_python MODULE "${gen}/dd_python.cpp" $<TARGET_OBJECTS:${target}_c>)
    add_dependencies(${target}_python ${target}_generate)
    target_include_directories(${target}_python SYSTEM PRIVATE ${Python3_INCLUDE_DIRS})
    target_compile_definitions(${target}_python PRIVATE PY_SSIZE_T_CLEAN Py_LIMITED_API=0x030A0000)
    target_link_libraries(${target}_python PRIVATE ${target})
    target_compile_options(${target}_python PRIVATE ${msvc})
    set(suffix ".abi3.so")
    if(WIN32)  # a module there names the library Python's functions are in: python3.lib, the stable API's of every CPython 3
      set(suffix ".pyd")
      target_link_directories(${target}_python PRIVATE ${Python3_LIBRARY_DIRS})
      target_link_libraries(${target}_python PRIVATE python3)
    endif()
    set_target_properties(${target}_python PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_VISIBILITY_PRESET hidden
                                                      VISIBILITY_INLINES_HIDDEN ON PREFIX "" OUTPUT_NAME "${GEN_PYTHON}" SUFFIX "${suffix}"
                                                      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${target}_python"
                                                      # MSVC's linker writes a <module>.lib nobody links, which is not to be the domain's own
                                                      ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${target}_python_link")
    if(APPLE)
      target_link_options(${target}_python PRIVATE "LINKER:-undefined,dynamic_lookup")
    elseif(UNIX)
      file(CONFIGURE OUTPUT "${gen}/python.map" CONTENT "{ global: PyInit_@GEN_PYTHON@; local: *; };\n" @ONLY)
      target_link_options(${target}_python PRIVATE "LINKER:--version-script=${gen}/python.map")
      set_target_properties(${target}_python PROPERTIES LINK_DEPENDS "${gen}/python.map")
    endif()
    add_custom_command(TARGET ${target}_python POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy "${gen}/${GEN_PYTHON}.pyi"
                                                                  "$<TARGET_FILE_DIR:${target}_python>/${GEN_PYTHON}.pyi")
  endif()

  add_executable(${target}_check "${gen}/dd_check.cpp")
  target_link_libraries(${target}_check PRIVATE ${target})
  set_target_properties(${target}_check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
  target_compile_options(${target}_check PRIVATE ${msvc})
  if(WIN32)
    target_sources(${target}_check PRIVATE "${DRIFTDOMAIN_ROOT}/runtime/windows/output.cpp" "${DRIFTDOMAIN_ROOT}/runtime/windows/utf8.manifest")
  endif()
endfunction()
