cmake_minimum_required(VERSION 3.21) # driftcore asks for 3.21

# driftdomain's metadomain on driftcore (DS-598): the .dd grammar, the reader of a domain's .dd files into dd-ir/0, and
# the `dd` CLI. October's generator (src/driftdomain, runtime/, cmake/driftdomain.cmake) is Python and stays apart.
project(driftdomain LANGUAGES C CXX)

# On Windows dd has the C++ library inside, as a machine that installs its wheel may have none (DS-1370); the libraries
# fetched below are built alike, or they would not link
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()
if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/W4> /utf-8 /permissive- /Zc:__cplusplus /bigobj)
  add_link_options($<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:/STACK:8388608>)  # as deep as on Linux, not Windows' 1 MB
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall> $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
                      $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>)
  add_compile_options(-ffp-contract=off)  # no compiler fuses a product and a sum: the same numbers on every processor (DS-1369)
endif()

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)
include(FetchContent)
include(fleet)

third_party(
  tree_sitter
  VERSION
  0.25.3
  ARCHIVE
  tree-sitter-0.25.3.tar.gz
  SHA256
  862fac52653bc7bc9d2cd0630483e6bdf3d02bcd23da956ca32663c4798a93e3
  ORIGIN
  https://github.com/tree-sitter/tree-sitter/archive/refs/tags/v0.25.3.tar.gz)
third_party(
  nlohmann_json
  VERSION
  3.11.3
  ARCHIVE
  json.tar.xz
  SHA256
  d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
  ORIGIN
  https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
third_party(
  googletest
  VERSION
  1.14.0
  ARCHIVE
  googletest-1.14.0.tar.gz
  SHA256
  8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7
  ORIGIN
  https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz)
set(JSON_BuildTests
    OFF
    CACHE INTERNAL "")
set(INSTALL_GTEST
    OFF
    CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json googletest)

# driftcore from deriva's GitLab at a release, moved at driftcore's next one
# (DS-1018: repositories on GitLab take the fleet from GitLab); in the fleet's
# CI, the same change's branch, else main, and cpp-pinned builds at this pin.
fleet_package(driftcore PUBLIC https://gitlab.semantiqa.dev/deriva/drift/driftcore.git
              PIN a58813e7920f2c28a817f16a7fe50efd50d4c961)  # v0.4.7: the viewer filters by the tags a tool declares, and a row says the box it is inherited from (DS-1377)

# the PoC's grammar (spike/dd-poc-syntax, syntax/grammar), unchanged
add_library(driftdomain_grammar STATIC grammar/src/parser.c)
target_include_directories(driftdomain_grammar PRIVATE grammar/src)
target_link_libraries(driftdomain_grammar PUBLIC driftcore::tree_sitter)

file(GLOB driftdomain_dd_SOURCES CONFIGURE_DEPENDS "src/dd/*.cpp")
# the rules the metadomain holds every domain to (DS-1379), carried in dd
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/domains/driftdomain/rules.dd" driftdomain_metadomain_rules)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/domains/driftdomain/rules.dd")
configure_file(src/dd/MetadomainRules.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/MetadomainRules.cpp" @ONLY)
list(APPEND driftdomain_dd_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/MetadomainRules.cpp")
add_library(driftdomain_dd STATIC ${driftdomain_dd_SOURCES})
add_library(driftdomain::dd ALIAS driftdomain_dd)
target_include_directories(driftdomain_dd PUBLIC include)
# the engine judges a name as the generated store does: one store::Values for both (DS-962); it reads the rules a
# document writes with the generated store's reader too, store::rules (DS-960), which its headers name
target_include_directories(driftdomain_dd PUBLIC runtime/include)
target_link_libraries(driftdomain_dd PUBLIC driftdomain_grammar nlohmann_json::nlohmann_json driftcore::driftcore)
# dd's version, as version.json gives it: the engine a fact base's frame names (DS-1044)
file(READ "${CMAKE_SOURCE_DIR}/version.json" driftdomain_version_json)
string(JSON driftdomain_version GET "${driftdomain_version_json}" version)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/version.json")
target_compile_definitions(driftdomain_dd PRIVATE DRIFTDOMAIN_VERSION="${driftdomain_version}")

add_executable(dd tools/dd/main.cpp)
target_link_libraries(dd PRIVATE driftdomain::dd)
if(WIN32)
  target_sources(dd PRIVATE runtime/windows/output.cpp runtime/windows/utf8.manifest)
endif()

# driftcore's live session (drift_core.live, DS-1071), which dd-live follows (src/driftdomain/live.py, DS-1327): copied
# into the build for a checkout's dd-live and its tests, and carried in the wheel beside driftdomain, as driftspec's
# wheel carries it; both pin the same driftcore (driftcore's RELEASING.md, case 1)
file(COPY "${driftcore_SOURCE_DIR}/python/drift_core" DESTINATION "${CMAKE_BINARY_DIR}/python" PATTERN __pycache__ EXCLUDE)

# the wheel (pyproject.toml, DS-979): dd and the style beside the Python package (the driftspec domain is driftspec's,
# DS-1190), and
# BUILD_INFO, its version then the git sha it is built from (CI_COMMIT_SHA in CI, else the checkout's HEAD)
if(DRIFTDOMAIN_WHEEL)
  if(DEFINED ENV{CI_COMMIT_SHA})
    set(driftdomain_revision "$ENV{CI_COMMIT_SHA}")
  else()
    execute_process(COMMAND git -C "${CMAKE_SOURCE_DIR}" rev-parse HEAD OUTPUT_VARIABLE driftdomain_revision
                    OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
  endif()
  file(WRITE "${CMAKE_BINARY_DIR}/BUILD_INFO" "${SKBUILD_PROJECT_VERSION}\n${driftdomain_revision}\n")
  install(TARGETS dd RUNTIME DESTINATION driftdomain/bin COMPONENT wheel)
  install(FILES .clang-format DESTINATION driftdomain RENAME clang-format COMPONENT wheel)
  install(FILES "${CMAKE_BINARY_DIR}/BUILD_INFO" DESTINATION driftdomain COMPONENT wheel)
  # the generated store's runtime (drift::dd::store, header only) and the JSON library it includes, so a store
  # generated from the installed wheel compiles with no checkout (DS-981)
  install(DIRECTORY runtime/include/drift DESTINATION driftdomain/runtime/include COMPONENT wheel)
  install(DIRECTORY runtime/windows DESTINATION driftdomain/runtime COMPONENT wheel)  # what a command links there (DS-1370)
  install(FILES "${nlohmann_json_SOURCE_DIR}/single_include/nlohmann/json.hpp"
          DESTINATION driftdomain/runtime/include/nlohmann COMPONENT wheel)
  # the functions that build a domain and its wheel, for find_package(driftdomain) (DS-1365), and the notices a domain's
  # wheel carries, as it compiles the JSON library in
  install(FILES cmake/driftdomain-config.cmake cmake/driftdomain_generate.cmake cmake/driftdomain_read.cmake cmake/driftdomain_wheel.cmake
          DESTINATION driftdomain/cmake COMPONENT wheel)
  install(FILES THIRD_PARTY_NOTICES.md DESTINATION driftdomain COMPONENT wheel)
  install(DIRECTORY runtime/typescript DESTINATION driftdomain/runtime COMPONENT wheel)  # what a TypeScript face shares (DS-1367)
  install(DIRECTORY "${driftcore_SOURCE_DIR}/python/drift_core" DESTINATION . COMPONENT wheel PATTERN __pycache__ EXCLUDE)
endif()

# The tests (DS-1190): what follows builds them, and they read driftspec's domain at driftspec.pin, which the configure
# fetches. The wheel builds dd alone and fetches nothing, so a build from source (driftspec's regenerate job installs
# driftdomain so) never reaches driftspec.
option(DRIFTDOMAIN_TESTS "build the tests; they fetch driftspec's domain at driftspec.pin" ${PROJECT_IS_TOP_LEVEL})
if(DRIFTDOMAIN_WHEEL OR NOT DRIFTDOMAIN_TESTS)
  return()
endif()
include(driftspec_domain)  # the driftspec domain the tests read, at driftspec.pin
include_directories(tests/support/engine/include)  # dd's engine over instances, which no command runs (DS-1379)
include_directories(tests/support/shell/include)  # a command run by the system's shell, Linux's or Windows' (DS-1370)

enable_testing()
# one test binary per test file, unit and integration, as the fleet's cpp-test runs every build/test_* it finds
file(GLOB driftdomain_TESTS CONFIGURE_DEPENDS "tests/unit/drift/dd/test_*.cpp" "tests/integration/drift/dd/test_*.cpp")
foreach(test_source ${driftdomain_TESTS})
  get_filename_component(test_name ${test_source} NAME_WE)
  add_executable(${test_name} ${test_source})
  target_link_libraries(${test_name} PRIVATE driftdomain::dd GTest::gtest_main)
  target_include_directories(${test_name} PRIVATE tests/unit/drift/dd)
  target_compile_definitions(${test_name} PRIVATE DD_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/reader"
                                                    DD_ENGINE_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/engine"
                                                    DD_DOMAINS="${DD_DRIFTSPEC}/domains"
                                                    DD_RULES_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/rules"
                                                    DD_INSTANCE_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/instances"
                                                    DD_METADOMAIN="${CMAKE_SOURCE_DIR}/domains/driftdomain"
                                                    DD_METADOMAIN_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/metadomain"
                                                    DD_DESIGN_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/design"
                                                    DD_GRAMMAR="${CMAKE_SOURCE_DIR}/grammar/src/grammar.json"
                                                    DD_GRAMMAR_NODE_TYPES="${CMAKE_SOURCE_DIR}/grammar/src/node-types.json")
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# the generated code's runtime (drift::dd::store, header only): a test binary per test file, as above
file(GLOB driftdomain_store_TESTS CONFIGURE_DEPENDS "tests/unit/drift/dd/store/test_*.cpp")
foreach(test_source ${driftdomain_store_TESTS})
  get_filename_component(test_name ${test_source} NAME_WE)
  set(test_name "test_store_${test_name}")
  string(REPLACE "test_store_test_" "test_store_" test_name "${test_name}")
  add_executable(${test_name} ${test_source})
  target_include_directories(${test_name} PRIVATE runtime/include)
  target_link_libraries(${test_name} PRIVATE nlohmann_json::nlohmann_json GTest::gtest_main)
  target_compile_definitions(${test_name} PRIVATE DD_ENGINE_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/engine")
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# the rule language's reader and evaluator in the runtime (DS-960): a test binary per test file, test_rules_<name>
file(GLOB driftdomain_rules_TESTS CONFIGURE_DEPENDS "tests/unit/drift/dd/store/rules/test_*.cpp"
     "tests/integration/drift/dd/store/rules/test_*.cpp")
foreach(test_source ${driftdomain_rules_TESTS})
  get_filename_component(test_name ${test_source} NAME_WE)
  string(REPLACE "test_" "test_rules_" test_name "${test_name}")
  add_executable(${test_name} ${test_source})
  target_include_directories(${test_name} PRIVATE runtime/include tests/unit/drift/dd/store/rules)
  target_link_libraries(${test_name} PRIVATE nlohmann_json::nlohmann_json GTest::gtest_main)
  target_compile_definitions(${test_name} PRIVATE DD_RULES_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/rules")
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
# the counted cost of the rule language (DS-1015): ctest stops it if a regression makes it hang (under 1 s now)
set_tests_properties(test_rules_cost PROPERTIES TIMEOUT 120)

# The domain generator (DS-966): a domain's C++ generated at build time, held to the engine's findings. One library
# and one golden test per generated domain: the engine's cases over its parcels and calls IRs, and the parcels domain
# read from its .dd by dd, over a week of it.
include(driftdomain_generate)
set(engine_fixtures "${CMAKE_SOURCE_DIR}/tests/fixtures/engine")
# abstract: an abstract kind and one derived from it; an instance of the abstract one is refused (DS-974)
driftdomain_generate(generated_abstract DD "${engine_fixtures}/abstract/domain")
add_executable(test_generated_abstract tests/integration/drift/dd/generated/test_generated_abstract.cpp)
target_link_libraries(test_generated_abstract PRIVATE generated_abstract GTest::gtest_main)
set_target_properties(test_generated_abstract PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
add_dependencies(test_generated_abstract generated_abstract_check)
target_compile_definitions(test_generated_abstract PRIVATE DD_ENGINE_FIXTURES="${engine_fixtures}"
                                                           DD_GENERATED_CHECK="$<TARGET_FILE:generated_abstract_check>")
add_test(NAME test_generated_abstract COMMAND test_generated_abstract)
# a domain's severity rows: what fails the check and what is kept apart, dd check and the generated command alike (DS-963)
driftdomain_generate(generated_severities DD "${engine_fixtures}/severities/domain")
add_executable(test_generated_severities tests/integration/drift/dd/generated/test_generated_severities.cpp)
target_link_libraries(test_generated_severities PRIVATE driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_severities PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
add_dependencies(test_generated_severities generated_severities_check)
target_compile_definitions(test_generated_severities PRIVATE DD_ENGINE_FIXTURES="${engine_fixtures}"
                                                             DD_GENERATED_CHECK="$<TARGET_FILE:generated_severities_check>")
add_test(NAME test_generated_severities COMMAND test_generated_severities)
driftdomain_generate(generated_parcels IR "${engine_fixtures}/parcels.ir.json" C_API domain)
driftdomain_generate(generated_calls IR "${engine_fixtures}/calls.ir.json" C_API domain)
driftdomain_generate(generated_held IR "${engine_fixtures}/held.ir.json" C_API domain)
# refs-union: a ref to several kinds, to any kind (*) and to a kind of a domain not loaded, resolved as the engine
# resolves them (DS-956), its checks binding an element of a ref and reading a member through two kinds (DS-964)
driftdomain_generate(generated_refs_union IR "${engine_fixtures}/refs-union.ir.json" C_API domain)
# quantifiers: any and all over a kind, a ref's instances and a list's values, and join (DS-964)
driftdomain_generate(generated_quantifiers IR "${engine_fixtures}/quantifiers.ir.json" C_API domain)
# depots, lockers: element bindings by written names, a check with no for, folder/resolved/same/targets/unknown (DS-964)
driftdomain_generate(generated_depots IR "${engine_fixtures}/depots.ir.json" C_API domain)
driftdomain_generate(generated_lockers IR "${engine_fixtures}/lockers.ir.json" C_API domain)
# trait-refs: a trait's ref and its inverse (!10)
driftdomain_generate(generated_trait_refs IR "${engine_fixtures}/trait-refs.ir.json" C_API domain)
# groups, cycles-closure: group and cycle bindings, report at, key, first/rest/count/join of a group, closure (DS-964)
driftdomain_generate(generated_groups IR "${engine_fixtures}/groups.ir.json" C_API domain)
driftdomain_generate(generated_cycles_closure IR "${engine_fixtures}/cycles-closure.ir.json" C_API domain)
# cycles-ids: two instances of one name are two nodes of a cycle walk, as ds keys its walk by id (DS-1055)
driftdomain_generate(generated_cycles_ids IR "${engine_fixtures}/cycles-ids.ir.json" C_API domain)
# places: place at closing(c) and at an entity, written or not, and one absent: at the subject then (DS-1048)
driftdomain_generate(generated_places IR "${engine_fixtures}/places.ir.json" C_API domain)
# expression forms: one check per form of DS-973 (first where, split, unique, first of a list, if, members), read
# from its .dd at build time; held to the engine's findings by name, for VER-00951-1
driftdomain_generate(generated_expression_forms DD "${engine_fixtures}/forms/domain")
add_executable(test_generated_expression_forms tests/integration/drift/dd/generated/test_generated_expression_forms.cpp)
target_link_libraries(test_generated_expression_forms PRIVATE generated_expression_forms GTest::gtest_main)
set_target_properties(test_generated_expression_forms PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_expression_forms PRIVATE DD_ENGINE_FIXTURES="${engine_fixtures}")
add_test(NAME test_generated_expression_forms COMMAND test_generated_expression_forms)
# outside(x.a): a refused attribute's values outside its enum kept by the generated store, its checks the engine's (DS-1109)
driftdomain_generate(generated_outside DD "${engine_fixtures}/outside/domain")
add_executable(test_generated_outside tests/integration/drift/dd/generated/test_generated_outside.cpp)
target_link_libraries(test_generated_outside PRIVATE generated_outside GTest::gtest_main)
set_target_properties(test_generated_outside PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_outside PRIVATE DD_ENGINE_FIXTURES="${engine_fixtures}")
add_test(NAME test_generated_outside COMMAND test_generated_outside)
# an enum's values in a set and in a list (DS-1382): the struct holds the enum, the checks find what the engine does
driftdomain_generate(generated_crates DD "${CMAKE_SOURCE_DIR}/tests/fixtures/enum-collections/crates.dd" C_API crates)
add_executable(test_generated_enum_collections tests/integration/drift/dd/generated/test_generated_enum_collections.cpp)
target_link_libraries(test_generated_enum_collections PRIVATE generated_crates generated_crates_c driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_enum_collections PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_enum_collections PRIVATE DD_CRATES="${CMAKE_SOURCE_DIR}/tests/fixtures/enum-collections")
add_test(NAME test_generated_enum_collections COMMAND test_generated_enum_collections)
# diagnostics and definitions (DS-1379): the store generated from a domain written with them finds what the engine does
driftdomain_generate(generated_diagnostics DD "${CMAKE_SOURCE_DIR}/tests/fixtures/diagnostics/new")
add_executable(test_generated_diagnostics tests/integration/drift/dd/generated/test_generated_diagnostics.cpp)
target_link_libraries(test_generated_diagnostics PRIVATE generated_diagnostics driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_diagnostics PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_diagnostics PRIVATE DD_ENGINE_FIXTURES="${engine_fixtures}")
add_test(NAME test_generated_diagnostics COMMAND test_generated_diagnostics)
# forms: predicate calls (recursive), the in operator, report at a ref, doubled braces in a message (DS-964)
driftdomain_generate(generated_forms IR "${engine_fixtures}/forms.ir.json" C_API domain)
# type-families: a domain's named types at any depth, an enum inside a collection, a map's default (DS-964)
driftdomain_generate(generated_type_families IR "${engine_fixtures}/type-families.ir.json" C_API domain)
# records: a list of records read as written, its fields, reachable (DS-964)
driftdomain_generate(generated_records IR "${engine_fixtures}/records.ir.json" C_API domain)
# revisions: names that carry a revision, E-REF-UNPINNED and W-REVISION-DRIFT (DS-961, DS-964)
driftdomain_generate(generated_revisions IR "${engine_fixtures}/revisions.ir.json" C_API domain)
# the whole driftspec domain, generated from domains/driftspec at build time, held to the engine over language/ (the
# boxes DS-973's golden holds the engine to, word for word with ds check) (DS-964)
file(GLOB_RECURSE driftspec_domain_dd CONFIGURE_DEPENDS "${DD_DRIFTSPEC}/domains/driftspec/*.dd")
driftdomain_generate(generated_driftspec DD ${driftspec_domain_dd} C_API domain)
# the driftspec sketch (DS-953's driftspec-domain/domain, as the reader example example-sketch): generated from its
# .dd at build time, held to the engine over the sketch's project/ and broken/ (DS-964)
file(GLOB sketch_dd CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/fixtures/reader/example-sketch/input/*.dd")
driftdomain_generate(generated_sketch_project DD ${sketch_dd} C_API domain)
driftdomain_generate(generated_sketch_broken DD ${sketch_dd} C_API domain)
driftdomain_generate(generated_parcels_dd DD "${CMAKE_SOURCE_DIR}/tests/fixtures/reader/domain-parcels/input" C_API domain)
foreach(domain parcels calls held parcels_dd refs_union quantifiers depots lockers trait_refs groups cycles_closure cycles_ids places forms type_families records revisions sketch_project sketch_broken driftspec)
  # and its C layer over the same cases (DS-1363): loaded, edited, built entity by entity, and checked
  add_executable(test_generated_${domain} tests/integration/drift/dd/generated/test_generated_goldens.cpp
                                          tests/integration/drift/dd/generated/test_c_layer_goldens.cpp)
  target_link_libraries(test_generated_${domain} PRIVATE generated_${domain}_c generated_${domain} GTest::gtest_main)
  set_target_properties(test_generated_${domain} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
  add_test(NAME test_generated_${domain} COMMAND test_generated_${domain})
endforeach()
target_compile_definitions(test_generated_parcels PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="parcels")
target_compile_definitions(test_generated_calls PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="calls")
target_compile_definitions(test_generated_held PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="held")
target_compile_definitions(test_generated_refs_union PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="refs-union")
target_compile_definitions(test_generated_quantifiers PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="quantifiers")
target_compile_definitions(test_generated_depots PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="depots")
target_compile_definitions(test_generated_lockers PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="lockers")
target_compile_definitions(test_generated_trait_refs PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="trait-refs")
target_compile_definitions(test_generated_groups PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="groups")
target_compile_definitions(test_generated_cycles_closure PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="cycles-closure")
target_compile_definitions(test_generated_cycles_ids PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="cycles-ids")
target_compile_definitions(test_generated_places PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="places")
target_compile_definitions(test_generated_forms PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="forms")
target_compile_definitions(test_generated_type_families PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="type-families")
target_compile_definitions(test_generated_records PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="records")
target_compile_definitions(test_generated_revisions PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="revisions")
target_compile_definitions(test_generated_driftspec PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}/language" DD_GENERATED_IR="*")
# the same generated domain over a document on which each of its checks fires (DS-964 review): its findings are dd
# check's, over domains/driftspec
add_executable(test_generated_driftspec_spec tests/integration/drift/dd/generated/test_generated_goldens.cpp)
target_link_libraries(test_generated_driftspec_spec PRIVATE generated_driftspec GTest::gtest_main)
set_target_properties(test_generated_driftspec_spec PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_driftspec_spec PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}/driftspec"
                                                                 DD_GENERATED_IR="*")
add_test(NAME test_generated_driftspec_spec COMMAND test_generated_driftspec_spec)
# the rules a document writes, evaluated by the generated driftspec store as dd check evaluates them, byte for byte,
# over every case of the rules oracle (DS-960, phase 4)
add_executable(test_generated_rules tests/integration/drift/dd/generated/test_generated_rules.cpp)
target_link_libraries(test_generated_rules PRIVATE generated_driftspec driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_rules PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_rules PRIVATE DD_RULES_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/rules"
                                                        DD_DOMAINS="${DD_DRIFTSPEC}/domains")
add_test(NAME test_generated_rules COMMAND test_generated_rules)
# instances named by their paths, and a ref among instances that share a name (DS-957): dd check over .dd folders and
# the generated driftspec and sketch stores over the documents the instance reader makes of them, byte for byte
add_executable(test_generated_paths tests/integration/drift/dd/generated/test_generated_paths.cpp)
target_link_libraries(test_generated_paths PRIVATE generated_driftspec driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_paths PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_paths PRIVATE DD_PATHS_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/paths"
                                                        DD_DOMAINS="${DD_DRIFTSPEC}/domains")
add_test(NAME test_generated_paths COMMAND test_generated_paths)
driftdomain_generate(generated_sketch_shared DD ${sketch_dd})
add_executable(test_generated_shared_names tests/integration/drift/dd/generated/test_generated_shared_names.cpp)
target_link_libraries(test_generated_shared_names PRIVATE generated_sketch_shared driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_shared_names PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_shared_names PRIVATE DD_PATHS_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/paths"
  DD_SKETCH_DOMAIN="${CMAKE_SOURCE_DIR}/tests/fixtures/reader/example-sketch/input")
add_test(NAME test_generated_shared_names COMMAND test_generated_shared_names)
# another spec's ids, their domain first (DS-957): dd check and the generated revisions store alike
add_executable(test_generated_spec_ids tests/integration/drift/dd/generated/test_generated_spec_ids.cpp)
target_link_libraries(test_generated_spec_ids PRIVATE generated_revisions driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_spec_ids PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_spec_ids PRIVATE DD_PATHS_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/paths"
                                                           DD_REVISIONS_IR="${engine_fixtures}/revisions.ir.json")
add_test(NAME test_generated_spec_ids COMMAND test_generated_spec_ids)
# an instance written more than once, read as one by dd check and the generated driftspec store alike (DS-955)
add_executable(test_generated_reopened tests/integration/drift/dd/generated/test_generated_reopened.cpp)
target_link_libraries(test_generated_reopened PRIVATE generated_driftspec driftdomain::dd GTest::gtest_main)
set_target_properties(test_generated_reopened PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_generated_reopened PRIVATE DD_REOPENED_FIXTURE="${CMAKE_SOURCE_DIR}/tests/fixtures/reopened"
                                                           DD_DOMAINS="${DD_DRIFTSPEC}/domains")
add_test(NAME test_generated_reopened COMMAND test_generated_reopened)
target_compile_definitions(test_generated_sketch_project PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="sketch-project")
target_compile_definitions(test_generated_sketch_broken PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}" DD_GENERATED_IR="sketch-broken")
target_compile_definitions(test_generated_parcels_dd PRIVATE DD_GENERATED_FIXTURES="${engine_fixtures}/parcels-week"
                                                           DD_GENERATED_IR="parcels" DD_GENERATED_GOLDEN="parcels.findings.json")
# the generated command, over the runtime, prints the engine's document
add_executable(test_generated_command tests/integration/drift/dd/generated/test_generated_command.cpp)
target_link_libraries(test_generated_command PRIVATE GTest::gtest_main)
add_dependencies(test_generated_command generated_parcels_dd_check)
target_compile_definitions(test_generated_command PRIVATE DD_GENERATED_CHECK="$<TARGET_FILE:generated_parcels_dd_check>"
                                                          DD_GENERATED_WEEK="${engine_fixtures}/parcels-week")
add_test(NAME test_generated_command COMMAND test_generated_command)

# DS-968: the driftspec domain's artefacts module as ds's own C++ (python -m driftdomain.ir.dsgenerator), read by dd
# and generated at build time, held to the files ds was built and proven with (tests/fixtures/dsgenerator)
file(GLOB_RECURSE driftspec_dd CONFIGURE_DEPENDS "${DD_DRIFTSPEC}/domains/driftspec/*.dd")
file(GLOB dsgenerator_files "${CMAKE_SOURCE_DIR}/src/driftdomain/ir/*.py")
set(ds_artefacts "${CMAKE_BINARY_DIR}/ds_artefacts")
add_custom_command(
  OUTPUT "${ds_artefacts}/driftspec.ir.json"
  COMMAND ${CMAKE_COMMAND} "-DDD=$<TARGET_FILE:dd>" "-DPATHS=${DD_DRIFTSPEC}/domains/driftspec"
          "-DOUT=${ds_artefacts}/driftspec.ir.json" -P "${CMAKE_SOURCE_DIR}/cmake/driftdomain_read.cmake"
  DEPENDS ${driftspec_dd} dd "${CMAKE_SOURCE_DIR}/cmake/driftdomain_read.cmake"
  COMMENT "driftdomain: reading the driftspec domain"
  VERBATIM)
# DS-1079: one target owns each generated set and everything that reads it depends on that target. Under Makefiles a
# custom command whose output no single target owns is copied into every target that lists it, and the copies ran at
# once in a parallel build: the IR read up to 8 times, emptied while another generator read it.
add_custom_target(ds_ir DEPENDS "${ds_artefacts}/driftspec.ir.json")
add_custom_command(
  OUTPUT "${ds_artefacts}/src/ds/check/ArtefactChecks.cpp"
  BYPRODUCTS "${ds_artefacts}/include/drift/ds/check/ArtefactChecks.hpp" "${ds_artefacts}/src/ds/model/MetamodelArtefacts.cpp"
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only artefacts
          --class ArtefactChecks --codes W-REQ-NO-VERIFICATION,W-VER-NO-TEST --out "${ds_artefacts}" --source domains/driftspec
  DEPENDS "${ds_artefacts}/driftspec.ir.json" ${dsgenerator_files} "${DD_DRIFTSPEC}/mappings/driftspec.json"
  COMMENT "driftdomain: generating the driftspec domain's artefacts for ds"
  VERBATIM)
add_custom_target(ds_artefacts_generate DEPENDS "${ds_artefacts}/src/ds/check/ArtefactChecks.cpp")
add_dependencies(ds_artefacts_generate ds_ir)
add_executable(test_ds_artefacts tests/integration/drift/dd/generated/test_ds_artefacts.cpp)
target_link_libraries(test_ds_artefacts PRIVATE GTest::gtest_main)
add_dependencies(test_ds_artefacts ds_artefacts_generate)
target_compile_definitions(test_ds_artefacts PRIVATE DS_GENERATED="${ds_artefacts}"
                                                     DS_GOLDENS="${CMAKE_SOURCE_DIR}/tests/fixtures/dsgenerator")
add_test(NAME test_ds_artefacts COMMAND test_ds_artefacts)

# Every other module of the driftspec domain as ds's Metamodel tables alone (DS-1026): its field types mapped to ds's,
# each module appending its own kinds and leaving artefact() to artefacts
set(ds_modules "${CMAKE_BINARY_DIR}/ds_modules")
set(ds_module_outputs "")
foreach(module structure behaviour logic views)
  string(SUBSTRING "${module}" 0 1 first)
  string(TOUPPER "${first}" first)
  string(SUBSTRING "${module}" 1 -1 rest)
  set(out "${ds_modules}/src/ds/model/Metamodel${first}${rest}.cpp")
  add_custom_command(
    OUTPUT "${out}"
    COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
            "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only ${module}
            --out "${ds_modules}" --source domains/driftspec
    DEPENDS "${ds_artefacts}/driftspec.ir.json" ${dsgenerator_files} "${DD_DRIFTSPEC}/mappings/driftspec.json"
    COMMENT "driftdomain: generating the driftspec domain's ${module} tables for ds"
    VERBATIM)
  list(APPEND ds_module_outputs "${out}")
endforeach()
add_custom_target(ds_modules_generate DEPENDS ${ds_module_outputs})
add_dependencies(ds_modules_generate ds_ir)
add_executable(test_ds_modules tests/integration/drift/dd/generated/test_ds_modules.cpp)
target_link_libraries(test_ds_modules PRIVATE GTest::gtest_main)
add_dependencies(test_ds_modules ds_modules_generate)
target_compile_definitions(test_ds_modules PRIVATE DS_MODULES="${ds_modules}/src/ds/model")
add_test(NAME test_ds_modules COMMAND test_ds_modules)
# The five modules linked into one program against a double of ds's Metamodel (DS-1026): they link once
add_executable(test_ds_modules_link tests/integration/drift/dd/generated/test_ds_modules_link.cpp
                                    "${ds_artefacts}/src/ds/model/MetamodelArtefacts.cpp" ${ds_module_outputs})
add_dependencies(test_ds_modules_link ds_artefacts_generate ds_modules_generate)
target_include_directories(test_ds_modules_link PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/dstables/include")
target_link_libraries(test_ds_modules_link PRIVATE GTest::gtest_main)
set_target_properties(test_ds_modules_link PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_ds_modules_link COMMAND test_ds_modules_link)

# ds's whole table of kinds in one file, in the order ds lists them (DS-1189): every kind of the domain, top, identity,
# the families' keys and the written name left out, from the mapping's table; linked against the same double
set(ds_kinds "${CMAKE_BINARY_DIR}/ds_kinds")
add_custom_command(
  OUTPUT "${ds_kinds}/src/ds/model/MetamodelKinds.cpp"
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only kinds
          --out "${ds_kinds}" --source domains/driftspec
  DEPENDS "${ds_artefacts}/driftspec.ir.json" ${dsgenerator_files} "${DD_DRIFTSPEC}/mappings/driftspec.json"
  COMMENT "driftdomain: generating ds's table of kinds"
  VERBATIM)
add_custom_target(ds_kinds_generate DEPENDS "${ds_kinds}/src/ds/model/MetamodelKinds.cpp")
add_dependencies(ds_kinds_generate ds_ir)
add_executable(test_ds_kinds_link tests/integration/drift/dd/generated/test_ds_kinds_link.cpp "${ds_kinds}/src/ds/model/MetamodelKinds.cpp")
add_dependencies(test_ds_kinds_link ds_kinds_generate)
target_include_directories(test_ds_kinds_link PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/dstables/include")
target_link_libraries(test_ds_kinds_link PRIVATE nlohmann_json::nlohmann_json GTest::gtest_main)
target_compile_definitions(test_ds_kinds_link PRIVATE DS_IR="${ds_artefacts}/driftspec.ir.json"
                                                      DS_MAPPING="${DD_DRIFTSPEC}/mappings/driftspec.json"
                                                      DS_METAMODEL="${CMAKE_SOURCE_DIR}/tests/fixtures/engine/driftspec/ds/metamodel.json")
set_target_properties(test_ds_kinds_link PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_ds_kinds_link COMMAND test_ds_kinds_link)

# The driftspec domain's catalogue as ds's Code.hpp and Codes.cpp (DS-1183), compiled against a double of ds's Metamodel
# (tests/support/dscodes) and handed to driftcore's catalogue as ds hands it: every code of the domain, in its order
set(ds_codes "${CMAKE_BINARY_DIR}/ds_codes")
add_custom_command(
  OUTPUT "${ds_codes}/src/ds/model/Codes.cpp"
  BYPRODUCTS "${ds_codes}/include/drift/ds/model/Code.hpp"
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only codes
          --out "${ds_codes}" --source domains/driftspec
  DEPENDS "${ds_artefacts}/driftspec.ir.json" ${dsgenerator_files} "${DD_DRIFTSPEC}/mappings/driftspec.json"
  COMMENT "driftdomain: generating the driftspec domain's catalogue for ds"
  VERBATIM)
add_custom_target(ds_codes_generate DEPENDS "${ds_codes}/src/ds/model/Codes.cpp")
add_dependencies(ds_codes_generate ds_ir)
add_executable(test_ds_codes tests/integration/drift/dd/generated/test_ds_codes.cpp "${ds_codes}/src/ds/model/Codes.cpp")
add_dependencies(test_ds_codes ds_codes_generate)
target_include_directories(test_ds_codes PRIVATE "${ds_codes}/include" "${CMAKE_SOURCE_DIR}/tests/support/dscodes/include")
target_link_libraries(test_ds_codes PRIVATE driftcore::driftcore nlohmann_json::nlohmann_json GTest::gtest_main)
target_compile_definitions(test_ds_codes PRIVATE DS_IR="${ds_artefacts}/driftspec.ir.json" DS_CODES="${ds_codes}")
add_test(NAME test_ds_codes COMMAND test_ds_codes)

# The generator refuses what it cannot write (DS-968): run as the build runs it, on a fixture domain.
add_executable(test_ds_generator_refusals tests/integration/drift/dd/generated/test_ds_generator_refusals.cpp)
target_link_libraries(test_ds_generator_refusals PRIVATE GTest::gtest_main)
target_compile_definitions(test_ds_generator_refusals PRIVATE DS_PYTHON="${Python3_EXECUTABLE}" DS_ROOT="${CMAKE_SOURCE_DIR}"
                           DS_REFUSED="${CMAKE_SOURCE_DIR}/tests/fixtures/dsgenerator" DS_OUT="${CMAKE_BINARY_DIR}/ds_refused")
add_test(NAME test_ds_generator_refusals COMMAND test_ds_generator_refusals)

# What the generated checks cost as the model grows (DS-968, DS-953's rule), in instructions by prueba's counter
# (DDEV-1655): the build takes its header when pointed at one (CI installs the pinned wheel, .prueba in .gitlab-ci.yml);
# without it, or where the machine cannot count, the test skips naming why. The checks compile against a double of
# ds's model, since driftdomain does not build ds.
set(PRUEBA_INCLUDE_DIR "$ENV{PRUEBA_INCLUDE_DIR}" CACHE PATH "prueba's C++ include directory (<prueba>/src/prueba/include)")
if(PRUEBA_INCLUDE_DIR AND NOT EXISTS "${PRUEBA_INCLUDE_DIR}/prueba/Instructions.hpp")
  message(FATAL_ERROR "PRUEBA_INCLUDE_DIR=${PRUEBA_INCLUDE_DIR} holds no prueba/Instructions.hpp")
endif()
add_executable(test_ds_artefact_cost tests/integration/drift/dd/generated/test_ds_artefact_cost.cpp
                                     "${ds_artefacts}/src/ds/check/ArtefactChecks.cpp")
add_dependencies(test_ds_artefact_cost ds_artefacts_generate)
target_include_directories(test_ds_artefact_cost PRIVATE "${ds_artefacts}/include"
                                                         "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include")
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_ds_artefact_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_ds_artefact_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_ds_artefact_cost PRIVATE driftcore::driftcore GTest::gtest_main)
add_test(NAME test_ds_artefact_cost COMMAND test_ds_artefact_cost)
# the hang guard: a runaway never reaches the test's own bound, so ctest stops it (about 0.1 s taken)
set_tests_properties(test_ds_artefact_cost PROPERTIES TIMEOUT 60)

# The checks the generator writes, generated from domains/driftspec, compiled against the double of ds's model and run
# on the conformance case's workspace, give what ds at DS_VERSION recorded of it: a code of several checks and a field a kind
# does not declare (DS-1028: W-PARENT-IGNORED, W-DEFINITION-NO-CASE), the text forms (DS-1029: W-RULE-NO-CLAIM,
# W-DIAGRAM-DEPTH), any over a closure (DS-1030: W-USECASE-UNREALISED), a binding over unknown(x), values and kind(x)
# (DS-1031: W-FIELD-UNKNOWN's checks over a kind of ds, in every module), a check over a base under each kind descending
# from it (DS-1032: W-FIELD-UNKNOWN over common.artefact and common.structure), unique, stem, an enum's members, first
# over them, one-edit-apart and a value that may be absent (DS-1033: W-LANGUAGE-UNKNOWN), a step's label as ds's
# Entity::name (DS-1047: W-WALK-EMPTY), a member binding, a flag and a place at the member (DS-1049: E-DATACLASS-ABSTRACT),
# any along a plain ref, its where opening with kind() (DS-1108: W-CST-NO-VERIFICATION), a binding over outside(x.f),
# over every module's kinds as ds's one FieldChecks (DS-1109: W-FIELD-VALUE)
set(ds_several "${CMAKE_BINARY_DIR}/ds_generated_checks")
set(ds_check_sources "")  # the six generated families, named once (DS-1079)
foreach(family Artefact Logic View Behaviour Structure Field)
  list(APPEND ds_check_sources "${ds_several}/src/ds/check/${family}Checks.cpp")
endforeach()
add_custom_command(
  OUTPUT ${ds_check_sources}
  BYPRODUCTS "${ds_several}/include/drift/ds/check/ArtefactChecks.hpp" "${ds_several}/include/drift/ds/check/LogicChecks.hpp"
             "${ds_several}/include/drift/ds/check/ViewChecks.hpp" "${ds_several}/include/drift/ds/check/BehaviourChecks.hpp"
             "${ds_several}/include/drift/ds/check/StructureChecks.hpp" "${ds_several}/include/drift/ds/check/FieldChecks.hpp"
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only artefacts
          --class ArtefactChecks --codes W-PARENT-IGNORED,W-USECASE-UNREALISED,W-FIELD-UNKNOWN,E-REFINES-CYCLE,E-INHERITANCE-CYCLE,W-CST-NO-VERIFICATION --out "${ds_several}"
          --source domains/driftspec
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only logic
          --class LogicChecks --codes W-DEFINITION-NO-CASE,W-RULE-NO-CLAIM,W-FIELD-UNKNOWN --out "${ds_several}"
          --source domains/driftspec
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only views
          --class ViewChecks --codes W-DIAGRAM-DEPTH,W-FIELD-UNKNOWN,W-WALK-EMPTY,W-DIAGRAM-NEIGHBOURS --out "${ds_several}"
          --source domains/driftspec
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only behaviour
          --class BehaviourChecks --codes W-FIELD-UNKNOWN,E-MSG-ARITY --out "${ds_several}" --source domains/driftspec
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only structure
          --class StructureChecks --codes W-FIELD-UNKNOWN,W-LANGUAGE-UNKNOWN,E-DATACLASS-ABSTRACT,E-INHERITANCE-CYCLE,W-OPERATION-NO-BEHAVIOUR,W-INTERFACE-SIGNATURE --out "${ds_several}"
          --source domains/driftspec
  COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_SOURCE_DIR}" ${CMAKE_COMMAND} -E env "PYTHONPATH=${CMAKE_SOURCE_DIR}/src"
          "${Python3_EXECUTABLE}" -m driftdomain.ir.dsgenerator "${ds_artefacts}/driftspec.ir.json" --mapping "${DD_DRIFTSPEC}/mappings/driftspec.json" --only all
          --class FieldChecks --codes W-FIELD-VALUE --out "${ds_several}" --source domains/driftspec
  DEPENDS "${ds_artefacts}/driftspec.ir.json" ${dsgenerator_files} "${DD_DRIFTSPEC}/mappings/driftspec.json"
  COMMENT "driftdomain: generating the checks proven against ds's findings"
  VERBATIM)
add_custom_target(ds_checks_generate DEPENDS ${ds_check_sources})
add_dependencies(ds_checks_generate ds_ir)
# DS-1079: every program that compiles a generated ds check builds after the checks' one owner, found by its sources so
# the next test that compiles them needs no list kept by hand; deferred to the end of the directory, so a target
# added after this line is seen too
function(ds_checks_after_their_owner)
  get_property(programs DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY BUILDSYSTEM_TARGETS)
  foreach(program IN LISTS programs)
    get_target_property(type ${program} TYPE)
    if(NOT type STREQUAL "EXECUTABLE")
      continue()
    endif()
    get_target_property(sources ${program} SOURCES)
    foreach(source IN LISTS sources)
      string(FIND "${source}" "${ds_several}/src/" at)  # a prefix compared as text: the build path is no pattern
      if(at EQUAL 0)
        add_dependencies(${program} ds_checks_generate)
        break()
      endif()
    endforeach()
  endforeach()
endfunction()
cmake_language(DEFER CALL ds_checks_after_their_owner)
add_executable(test_ds_generated_checks tests/integration/drift/dd/generated/test_ds_generated_checks.cpp
                                        ${ds_check_sources})
target_include_directories(test_ds_generated_checks PRIVATE "${ds_several}/include"
                                                          "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include"
                                                          "${CMAKE_SOURCE_DIR}/runtime/include")  # Values, DS-1088
target_link_libraries(test_ds_generated_checks PRIVATE driftcore::driftcore nlohmann_json::nlohmann_json GTest::gtest_main)
target_compile_definitions(test_ds_generated_checks PRIVATE DS_CASE="${CMAKE_SOURCE_DIR}/tests/fixtures/engine/driftspec/ds"
                                                          DS_MAPPING="${DD_DRIFTSPEC}/mappings/driftspec.json"
                                                          DS_IR="${ds_artefacts}/driftspec.ir.json")  # its contains refs (DS-1096)
add_test(NAME test_ds_generated_checks COMMAND test_ds_generated_checks)
# The text forms cost in proportion to the model (DS-1029, DS-953's rule), counted as test_ds_artefact_cost counts
add_executable(test_ds_text_cost tests/integration/drift/dd/generated/test_ds_text_cost.cpp
                                 "${ds_several}/src/ds/check/LogicChecks.cpp" "${ds_several}/src/ds/check/ViewChecks.cpp")
target_include_directories(test_ds_text_cost PRIVATE "${ds_several}/include" "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include")
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_ds_text_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_ds_text_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_ds_text_cost PRIVATE driftcore::driftcore GTest::gtest_main)
add_test(NAME test_ds_text_cost COMMAND test_ds_text_cost)
set_tests_properties(test_ds_text_cost PROPERTIES TIMEOUT 60)  # the hang guard, as test_ds_artefact_cost's
# the cycle walk (DS-1051): one per cycle check over its kinds, as ds's one walk finds them; its cost counted as above
add_executable(test_ds_cycle_walk tests/integration/drift/dd/generated/test_ds_cycle_walk.cpp
                                  "${ds_several}/src/ds/check/ArtefactChecks.cpp" "${ds_several}/src/ds/check/StructureChecks.cpp")
target_include_directories(test_ds_cycle_walk PRIVATE "${ds_several}/include" "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include")
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_ds_cycle_walk SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_ds_cycle_walk PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_ds_cycle_walk PRIVATE driftcore::driftcore GTest::gtest_main)
add_test(NAME test_ds_cycle_walk COMMAND test_ds_cycle_walk)
set_tests_properties(test_ds_cycle_walk PROPERTIES TIMEOUT 60)  # the hang guard
# E-MSG-ARITY (DS-1063): a message's calls and an operation's parameters, its cost counted as above
add_executable(test_ds_arity_cost tests/integration/drift/dd/generated/test_ds_arity_cost.cpp
                                  "${ds_several}/src/ds/check/BehaviourChecks.cpp")
target_include_directories(test_ds_arity_cost PRIVATE "${ds_several}/include" "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include")
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_ds_arity_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_ds_arity_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_ds_arity_cost PRIVATE driftcore::driftcore GTest::gtest_main)
add_test(NAME test_ds_arity_cost COMMAND test_ds_arity_cost)
set_tests_properties(test_ds_arity_cost PROPERTIES TIMEOUT 60)  # the hang guard
# any over a closure costs in proportion to the model (DS-1030), counted as test_ds_artefact_cost counts
add_executable(test_ds_closure_cost tests/integration/drift/dd/generated/test_ds_closure_cost.cpp
                                    "${ds_several}/src/ds/check/ArtefactChecks.cpp")
target_include_directories(test_ds_closure_cost PRIVATE "${ds_several}/include" "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include")
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_ds_closure_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_ds_closure_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_ds_closure_cost PRIVATE driftcore::driftcore GTest::gtest_main)
add_test(NAME test_ds_closure_cost COMMAND test_ds_closure_cost)
set_tests_properties(test_ds_closure_cost PROPERTIES TIMEOUT 60)
# a binding over unknown(x) costs in proportion to the model (DS-1031), counted as test_ds_artefact_cost counts
add_executable(test_ds_fields_cost tests/integration/drift/dd/generated/test_ds_fields_cost.cpp
                                   "${ds_several}/src/ds/check/BehaviourChecks.cpp" "${ds_several}/src/ds/check/LogicChecks.cpp"
                                   "${ds_several}/src/ds/check/ViewChecks.cpp" "${ds_several}/src/ds/check/StructureChecks.cpp")
target_include_directories(test_ds_fields_cost PRIVATE "${ds_several}/include" "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include")
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_ds_fields_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_ds_fields_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_ds_fields_cost PRIVATE driftcore::driftcore GTest::gtest_main)
add_test(NAME test_ds_fields_cost COMMAND test_ds_fields_cost)
set_tests_properties(test_ds_fields_cost PROPERTIES TIMEOUT 60)
# W-LANGUAGE-UNKNOWN costs in proportion to the model (DS-1033), counted as test_ds_artefact_cost counts
add_executable(test_ds_language_cost tests/integration/drift/dd/generated/test_ds_language_cost.cpp
                                     "${ds_several}/src/ds/check/StructureChecks.cpp")
target_include_directories(test_ds_language_cost PRIVATE "${ds_several}/include" "${CMAKE_SOURCE_DIR}/tests/support/dsdouble/include")
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_ds_language_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_ds_language_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_ds_language_cost PRIVATE driftcore::driftcore GTest::gtest_main)
add_test(NAME test_ds_language_cost COMMAND test_ds_language_cost)
set_tests_properties(test_ds_language_cost PROPERTIES TIMEOUT 60)
# Every cost test has its hang guard: ctest lists each with a TIMEOUT (DS-1029)
add_executable(test_ds_cost_timeouts tests/integration/drift/dd/generated/test_ds_cost_timeouts.cpp)
target_link_libraries(test_ds_cost_timeouts PRIVATE nlohmann_json::nlohmann_json GTest::gtest_main)
target_compile_definitions(test_ds_cost_timeouts PRIVATE DS_CTEST="${CMAKE_CTEST_COMMAND}" DS_BUILD="${CMAKE_BINARY_DIR}")
add_test(NAME test_ds_cost_timeouts COMMAND test_ds_cost_timeouts)

# The C layer of a domain (DS-1363): the shop's, written in .dd, used from C, and the metadomain's, over the shop written
# as its instances; both held to dd check over the same data
driftdomain_generate(generated_shop DD "${CMAKE_SOURCE_DIR}/tests/fixtures/capi/shop/shop.dd" PYTHON shop)
driftdomain_generate(generated_metadomain DD "${CMAKE_SOURCE_DIR}/domains/driftdomain" C_API metadomain PYTHON metadomain)
add_executable(test_c_layer tests/integration/drift/dd/generated/test_c_layer.cpp tests/integration/drift/dd/generated/shop_scenarios.c)
target_link_libraries(test_c_layer PRIVATE generated_shop_c generated_metadomain_c driftdomain::dd GTest::gtest_main)
set_target_properties(test_c_layer PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(NOT MSVC)
  target_compile_options(test_c_layer PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wpedantic -Werror>)
endif()
target_compile_definitions(test_c_layer PRIVATE DD_SHOP="${CMAKE_SOURCE_DIR}/tests/fixtures/capi/shop" DD_METADOMAIN="${CMAKE_SOURCE_DIR}/domains/driftdomain"
                                                DD_META_INSTANCES="${CMAKE_SOURCE_DIR}/tests/fixtures/metadomain")
target_compile_definitions(test_c_layer PRIVATE DD_SHOP_HEADER="${CMAKE_CURRENT_BINARY_DIR}/generated_shop_generated/shop.h")
if(UNIX AND NOT APPLE AND CMAKE_NM)
  target_compile_definitions(test_c_layer PRIVATE DD_NM="${CMAKE_NM}" DD_SHOP_LIBRARY="$<TARGET_FILE:generated_shop_c>")
endif()
add_test(NAME test_c_layer COMMAND test_c_layer)

# The Python module of a domain (DS-1364): the shop's, used from Python, and again under AddressSanitizer where the
# compiler has it; and the metadomain's
add_executable(test_python_face tests/integration/drift/dd/generated/test_python_face.cpp)
add_dependencies(test_python_face generated_shop_python generated_metadomain_python)
target_link_libraries(test_python_face PRIVATE driftdomain::dd GTest::gtest_main)
target_compile_definitions(test_python_face PRIVATE DD_PYTHON="${Python3_EXECUTABLE}" DD_SHOP="${CMAKE_SOURCE_DIR}/tests/fixtures/capi/shop"
  DD_SHOP_SCENARIOS="${CMAKE_SOURCE_DIR}/tests/integration/drift/dd/generated/shop_scenarios.py"
  DD_SOURCES="${CMAKE_SOURCE_DIR}/src" DD_SHOP_PYTHON="$<TARGET_FILE_DIR:generated_shop_python>" DD_META_PYTHON="$<TARGET_FILE_DIR:generated_metadomain_python>"
  DD_METADOMAIN="${CMAKE_SOURCE_DIR}/domains/driftdomain" DD_META_INSTANCES="${CMAKE_SOURCE_DIR}/tests/fixtures/metadomain")
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND UNIX AND NOT APPLE)
  execute_process(COMMAND ${CMAKE_CXX_COMPILER} -print-file-name=libasan.so OUTPUT_VARIABLE DD_ASAN_RUNTIME OUTPUT_STRIP_TRAILING_WHITESPACE)
  execute_process(COMMAND ${CMAKE_CXX_COMPILER} -print-file-name=libstdc++.so.6 OUTPUT_VARIABLE DD_CXX_RUNTIME OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(IS_ABSOLUTE "${DD_ASAN_RUNTIME}" AND IS_ABSOLUTE "${DD_CXX_RUNTIME}")
    set(gen "${CMAKE_CURRENT_BINARY_DIR}/generated_shop_generated")
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter Development.Module)
    add_library(shop_python_asan MODULE "${gen}/dd_python.cpp" "${gen}/dd_c.cpp" "${gen}/dd_store.cpp")
    set_source_files_properties("${gen}/dd_python.cpp" "${gen}/dd_c.cpp" "${gen}/dd_store.cpp" PROPERTIES GENERATED ON)
    add_dependencies(shop_python_asan generated_shop_generate)
    target_include_directories(shop_python_asan PRIVATE "${gen}" "${gen}/include" runtime/include)
    target_include_directories(shop_python_asan SYSTEM PRIVATE ${Python3_INCLUDE_DIRS})
    target_link_libraries(shop_python_asan PRIVATE nlohmann_json::nlohmann_json)
    target_compile_definitions(shop_python_asan PRIVATE PY_SSIZE_T_CLEAN Py_LIMITED_API=0x030A0000)
    target_compile_options(shop_python_asan PRIVATE -g1 -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_link_options(shop_python_asan PRIVATE -fsanitize=address,undefined)
    set_target_properties(shop_python_asan PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON PREFIX "" OUTPUT_NAME shop SUFFIX ".abi3.so"
                                                      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shop_python_asan")
    add_dependencies(test_python_face shop_python_asan)
    target_compile_definitions(test_python_face PRIVATE DD_ASAN_RUNTIME="${DD_ASAN_RUNTIME} ${DD_CXX_RUNTIME}" DD_SHOP_ASAN="$<TARGET_FILE_DIR:shop_python_asan>")
  endif()
endif()
add_test(NAME test_python_face COMMAND test_python_face)

# drift::dd::python's unit tests: gtest in a module Python loads, as an extension links no libpython; test_python_units
# starts the Python that runs them, and gtest's arguments are its own
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter Development.Module)
file(GLOB driftdomain_python_TESTS CONFIGURE_DEPENDS "tests/unit/drift/dd/python/test_*.cpp")
add_library(python_units MODULE tests/unit/drift/dd/python/units.cpp ${driftdomain_python_TESTS})
target_include_directories(python_units PRIVATE runtime/include tests/unit/drift/dd/python)
target_include_directories(python_units SYSTEM PRIVATE ${Python3_INCLUDE_DIRS})
target_compile_definitions(python_units PRIVATE PY_SSIZE_T_CLEAN Py_LIMITED_API=0x030A0000)
set_target_properties(gtest PROPERTIES POSITION_INDEPENDENT_CODE ON)  # it goes inside a module
target_link_libraries(python_units PRIVATE GTest::gtest nlohmann_json::nlohmann_json)
set(python_suffix ".abi3.so")
if(WIN32)
  set(python_suffix ".pyd")
  target_link_directories(python_units PRIVATE ${Python3_LIBRARY_DIRS})
  target_link_libraries(python_units PRIVATE python3)
endif()
set_target_properties(python_units PROPERTIES PREFIX "" SUFFIX "${python_suffix}" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/python_units")
add_executable(test_python_units tests/unit/drift/dd/python/launch.cpp)
add_dependencies(test_python_units python_units)
target_compile_definitions(test_python_units PRIVATE DD_PYTHON="${Python3_EXECUTABLE}" DD_UNITS="$<TARGET_FILE_DIR:python_units>")
add_test(NAME test_python_units COMMAND test_python_units)

# What a generated domain's command finds against dd's engine and what it costs, at two sizes of an engine case (DS-964, DS-953's rule)
add_executable(test_generated_cost tests/integration/drift/dd/generated/test_generated_cost.cpp)
add_dependencies(test_generated_cost generated_depots_check generated_sketch_project_check generated_driftspec_check)
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_generated_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_generated_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")  # DS-999
target_link_libraries(test_generated_cost PRIVATE driftdomain::dd nlohmann_json::nlohmann_json GTest::gtest_main)
target_compile_definitions(test_generated_cost PRIVATE
  DD_ENGINE_FIXTURES="${engine_fixtures}"
  DD_DEPOTS_IR="${engine_fixtures}/depots.ir.json" DD_DEPOTS_CHECK="$<TARGET_FILE:generated_depots_check>"
  DD_SKETCH_DOMAIN="${CMAKE_SOURCE_DIR}/tests/fixtures/reader/example-sketch/input"
  DD_SKETCH_CHECK="$<TARGET_FILE:generated_sketch_project_check>"
  DD_DRIFTSPEC_DOMAIN="${DD_DRIFTSPEC}/domains/driftspec" DD_DRIFTSPEC_CHECK="$<TARGET_FILE:generated_driftspec_check>")
add_test(NAME test_generated_cost COMMAND test_generated_cost)
# a command that hangs never comes back from popen, so the test's own guard cannot see it: ctest stops it (the runs
# take about 1 s)
set_tests_properties(test_generated_cost PROPERTIES TIMEOUT 300)

# What generating ds's checks costs (DS-1184, REQ-01657-1): dd read of domains/driftspec and dsgenerator writing one
# class, each counted whole; held on a Release build (the runs take about 1 s)
add_executable(test_generation_cost tests/integration/drift/dd/generated/test_generation_cost.cpp)
add_dependencies(test_generation_cost dd)
if(PRUEBA_INCLUDE_DIR)
  target_include_directories(test_generation_cost SYSTEM PRIVATE "${PRUEBA_INCLUDE_DIR}")
endif()
target_include_directories(test_generation_cost PRIVATE "${CMAKE_SOURCE_DIR}/tests/support/counted/include")
target_link_libraries(test_generation_cost PRIVATE GTest::gtest_main)
target_compile_definitions(test_generation_cost PRIVATE DD_COMMAND="$<TARGET_FILE:dd>" DD_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
  DD_DRIFTSPEC="${DD_DRIFTSPEC}"
  DD_PYTHON="${Python3_EXECUTABLE}" DD_BUILD_TYPE="${CMAKE_BUILD_TYPE}")
add_test(NAME test_generation_cost COMMAND test_generation_cost)
set_tests_properties(test_generation_cost PROPERTIES TIMEOUT 300)
