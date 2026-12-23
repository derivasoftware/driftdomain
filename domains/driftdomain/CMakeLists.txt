# dd's own domain as a wheel, built as any domain's is (DS-1204): a project that has driftdomain only as pip installs it. The
# wheel, driftdomain_design, loads what `dd read --as domains/driftdomain DOMAIN...` writes and finds what is wrong in that design.
#   cmake -S domains/driftdomain -B <build> -Ddriftdomain_DIR=$(python -c "from driftdomain.installed import Installed; print(Installed().cmake())")
#   cmake --build <build> --target driftdomain_design_wheel
cmake_minimum_required(VERSION 3.24)
project(driftdomain_design LANGUAGES CXX)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../../version.json" manifest)
string(JSON version GET "${manifest}" version)
find_package(driftdomain REQUIRED)
driftdomain_generate(driftdomain_design DD "${CMAKE_CURRENT_SOURCE_DIR}" PYTHON driftdomain_design)
driftdomain_wheel(driftdomain_design VERSION "${version}" NAME driftdomain-design SUMMARY "The design of any domain written in .dd, held to dd's own domain")
