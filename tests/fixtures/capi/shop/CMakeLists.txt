# The pilot of a domain's wheel (DS-1365): the shop as a project of its own, which has driftdomain only as pip installs it.
#   cmake -S . -B <build> -Ddriftdomain_DIR=$(python -c "from driftdomain.installed import Installed; print(Installed().cmake())")
#   cmake --build <build> --target shop_wheel
cmake_minimum_required(VERSION 3.24)
project(shop LANGUAGES CXX)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
find_package(driftdomain REQUIRED)
driftdomain_generate(shop DD "${CMAKE_CURRENT_SOURCE_DIR}/shop.dd" PYTHON shop)
driftdomain_wheel(shop VERSION 0.1.0 NAME dd-shop SUMMARY "A shop: its customers, items and orders")
