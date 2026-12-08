# driftdomain_add_module(<target> DESIGN <dir> CONFIG <toml> [BACKEND capi|nanobind] [SOURCES <hand-written .cpp>...])
# Generates the model and its Python face from the DriftSpec domain at build time and builds the
# extension module. capi (the default) writes the CPython C API out and needs no binding library;
# nanobind needs nanobind found before. The hand-written methods go in SOURCES.
set(DRIFTDOMAIN_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(DRIFTDOMAIN_DS "$ENV{DS_BIN}" CACHE FILEPATH "the ds binary that exports the domain")
function(driftdomain_add_module target)
  cmake_parse_arguments(DD "" "DESIGN;CONFIG;BACKEND" "SOURCES" ${ARGN})
  if(NOT DD_BACKEND)
    set(DD_BACKEND capi)
  endif()
  set(gen "${CMAKE_CURRENT_BINARY_DIR}/${target}_generated")
  if(DD_BACKEND STREQUAL "capi")
    set(face "${gen}/module.cpp")
  else()
    set(face "${gen}/bindings.cpp")
  endif()
  file(GLOB_RECURSE domain_files "${DD_DESIGN}/*.ds")
  file(GLOB generator_files "${DRIFTDOMAIN_ROOT}/src/driftdomain/*.py")  # a new generator regenerates too
  add_custom_command(
    OUTPUT "${gen}/model.hpp" "${gen}/model.cpp" "${face}"
    COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${DRIFTDOMAIN_ROOT}/src" "DS_BIN=${DRIFTDOMAIN_DS}" "${Python_EXECUTABLE}" -m driftdomain generate "${DD_DESIGN}" --config "${DD_CONFIG}" --out "${gen}"
    DEPENDS ${domain_files} "${DD_CONFIG}" ${generator_files}
    COMMENT "driftdomain: generating ${target} (${DD_BACKEND}) from ${DD_DESIGN}")
  add_library(${target}_model STATIC "${gen}/model.cpp" ${DD_SOURCES})
  target_include_directories(${target}_model PUBLIC "${gen}" "${DRIFTDOMAIN_ROOT}/runtime/include")
  set_target_properties(${target}_model PROPERTIES POSITION_INDEPENDENT_CODE ON)
  if(DD_BACKEND STREQUAL "capi")
    Python_add_library(${target} MODULE WITH_SOABI "${face}" "${DRIFTDOMAIN_ROOT}/runtime/src_capi.cpp")
    # Py_ssize_t lengths in the C API calls the generator writes, defined before Python.h (runtime/include/driftdomain/capi.hpp)
    target_compile_definitions(${target} PRIVATE PY_SSIZE_T_CLEAN)
  else()
    nanobind_add_module(${target} NB_STATIC "${face}")
  endif()
  target_link_libraries(${target} PRIVATE ${target}_model)
endfunction()
