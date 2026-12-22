# What the TypeScript face's tests run (DS-1367), generated and built as a consumer does, by driftdomain_generate alone:
# the shop and the engine's parcels domain whole, and the types of every other domain of the fixtures. A project of its
# own, as it needs Emscripten and no compiler of the machine's code:
#
#   cmake -S tests/integration/typescript -B build/typescript -DDRIFTDOMAIN_DD=$PWD/build/dd \
#         -DDD_JSON_INCLUDE=$PWD/build/_deps/nlohmann_json-src/include
#   cmake --build build/typescript --target faces -j 8 && DD=$PWD/build/dd npm test
cmake_minimum_required(VERSION 3.21)
project(driftdomain_typescript_tests LANGUAGES CXX)

set(DD_JSON_INCLUDE "" CACHE PATH "the include folder that holds nlohmann/json.hpp")
add_library(nlohmann_json INTERFACE)
add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json)
target_include_directories(nlohmann_json INTERFACE "${DD_JSON_INCLUDE}")

get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
include("${root}/cmake/driftdomain_generate.cmake")
set(engine "${root}/tests/fixtures/engine")

add_custom_target(faces)
driftdomain_generate(shop DD "${root}/tests/fixtures/capi/shop/shop.dd" C_API shop TYPESCRIPT)
driftdomain_generate(parcels IR "${engine}/parcels.ir.json" C_API parcels TYPESCRIPT)
add_dependencies(faces shop_typescript parcels_typescript)

# the types alone of the metadomain and of every other domain the engine's goldens cover
driftdomain_generate(metadomain DD "${root}/domains/driftdomain" C_API metadomain TYPESCRIPT)
add_dependencies(faces metadomain_generate)
file(GLOB irs CONFIGURE_DEPENDS "${engine}/*.ir.json")
list(REMOVE_ITEM irs "${engine}/parcels.ir.json")
foreach(ir ${irs})
  get_filename_component(name "${ir}" NAME_WE)
  string(REPLACE "-" "_" name "${name}")
  driftdomain_generate(${name} IR "${ir}" C_API ${name} TYPESCRIPT)
  add_dependencies(faces ${name}_generate)
endforeach()
