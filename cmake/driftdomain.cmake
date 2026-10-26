# driftdomain_add_module(<target> DESIGN <dir> CONFIG <toml> [SOURCES <hand-written .cpp>...])
# Generates the model and the binding from the DriftSpec domain at build time and builds the
# Python extension module; the hand-written methods go in SOURCES.
set(DRIFTDOMAIN_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(DRIFTDOMAIN_DS "$ENV{DS_BIN}" CACHE FILEPATH "the ds binary that exports the domain")
function(driftdomain_add_module target)
  cmake_parse_arguments(DD "" "DESIGN;CONFIG" "SOURCES" ${ARGN})
  set(gen "${CMAKE_CURRENT_BINARY_DIR}/${target}_generated")
  file(GLOB_RECURSE domain_files "${DD_DESIGN}/*.ds")
  file(GLOB generator_files "${DRIFTDOMAIN_ROOT}/src/driftdomain/*.py")  # a new generator regenerates too
  add_custom_command(
    OUTPUT "${gen}/model.hpp" "${gen}/model.cpp" "${gen}/bindings.cpp"
    COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${DRIFTDOMAIN_ROOT}/src" "DS_BIN=${DRIFTDOMAIN_DS}" "${Python_EXECUTABLE}" -m driftdomain generate "${DD_DESIGN}" --config "${DD_CONFIG}" --out "${gen}"
    DEPENDS ${domain_files} "${DD_CONFIG}" ${generator_files}
    COMMENT "driftdomain: generating ${target} from ${DD_DESIGN}")
  add_library(${target}_model STATIC "${gen}/model.cpp" ${DD_SOURCES})
  target_include_directories(${target}_model PUBLIC "${gen}" "${DRIFTDOMAIN_ROOT}/runtime/include")
  set_target_properties(${target}_model PROPERTIES POSITION_INDEPENDENT_CODE ON)
  nanobind_add_module(${target} NB_STATIC "${gen}/bindings.cpp")
  target_link_libraries(${target} PRIVATE ${target}_model)
endfunction()
