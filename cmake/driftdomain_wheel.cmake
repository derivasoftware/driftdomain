# driftdomain_wheel(<target> VERSION <version> [NAME <distribution>] [SUMMARY <text>] [NOTICES <file>...])
#
# The wheel of a domain driftdomain_generate(<target> ... PYTHON <module>) builds (DS-1365): the target <target>_wheel
# writes wheels/<name>-<version>-cp310-abi3-<platform>.whl in the build, one file for every CPython from 3.10 on.
# pip installs it with nothing else: the store, its C layer and the C++ library are in the module. The platform is the
# machine's own (win_amd64, or linux_x86_64 and no manylinux): it runs where the C library is as new as where it was built. NAME is the
# module's when not given; NOTICES, the domain's licence files, go beside those of what dd compiles into it.
include_guard(GLOBAL)

function(driftdomain_wheel target)
  cmake_parse_arguments(WHEEL "" "VERSION;NAME;SUMMARY" "NOTICES" ${ARGN})
  if(WHEEL_UNPARSED_ARGUMENTS OR NOT WHEEL_VERSION)
    message(FATAL_ERROR "driftdomain_wheel(${target}): give VERSION <version>, and NAME, SUMMARY or NOTICES; not: ${WHEEL_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT TARGET ${target}_python)
    message(FATAL_ERROR "driftdomain_wheel(${target}): ${target} has no Python module; generate it with driftdomain_generate(${target} ... PYTHON <module>)")
  endif()
  get_target_property(module ${target}_python OUTPUT_NAME)
  if(NOT WHEEL_NAME)
    set(WHEEL_NAME "${module}")
  endif()
  if(UNIX AND NOT APPLE)
    # the C++ library inside, as the machine that installs the wheel may have an older one or none; no debug symbols
    target_link_options(${target}_python PRIVATE -static-libstdc++ -static-libgcc LINKER:-s)
  elseif(MSVC)  # the C++ library inside there too: Python brings C's and not C++'s
    set_target_properties(${target} ${target}_c ${target}_python PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
  set(notices "")
  foreach(notice "${DRIFTDOMAIN_NOTICES}" ${WHEEL_NOTICES})
    get_filename_component(notice "${notice}" ABSOLUTE)
    list(APPEND notices --notice "${notice}")
  endforeach()
  set(types "$<TARGET_FILE_DIR:${target}_python>/${module}.pyi")
  set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}_wheel.stamp")
  add_custom_command(
    OUTPUT "${stamp}"
    COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${DRIFTDOMAIN_PACKAGES}" "${Python3_EXECUTABLE}" -m driftdomain.wheel
            "$<TARGET_FILE:${target}_python>" "${types}" --module "${module}" --name "${WHEEL_NAME}" --version "${WHEEL_VERSION}"
            "--summary=${WHEEL_SUMMARY}" ${notices} --out "${CMAKE_CURRENT_BINARY_DIR}/wheels"
    COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
    DEPENDS ${target}_python "${DRIFTDOMAIN_PACKAGES}/driftdomain/wheel.py" "${DRIFTDOMAIN_NOTICES}" ${WHEEL_NOTICES}
    COMMENT "driftdomain: ${target}'s wheel"
    VERBATIM)
  add_custom_target(${target}_wheel DEPENDS "${stamp}")
endfunction()
