# find_package(driftdomain) over the installed wheel (DS-1365): driftdomain_generate and driftdomain_wheel, with the dd,
# the generators and the headers the wheel carries. Its folder is
#   python -c "from driftdomain.installed import Installed; print(Installed().cmake())"
# given as -Ddriftdomain_DIR.
if(NOT TARGET nlohmann_json::nlohmann_json)  # the one the runtime was tested with, carried beside it
  add_library(nlohmann_json::nlohmann_json INTERFACE IMPORTED GLOBAL)
  set_target_properties(nlohmann_json::nlohmann_json PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../runtime/include")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/driftdomain_generate.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/driftdomain_wheel.cmake")
