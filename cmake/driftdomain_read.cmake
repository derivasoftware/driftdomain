# cmake -DDD=<dd> -DPATHS=<file.dd|dir;...> -DOUT=<ir.json> -P driftdomain_read.cmake
# The domain read by dd into its IR document (dd read prints it), written to OUT; a domain dd refuses fails the build.
get_filename_component(folder "${OUT}" DIRECTORY)
file(MAKE_DIRECTORY "${folder}")
# written apart and renamed into place: a reader never sees the document half written or empty (DS-1079)
execute_process(
  COMMAND "${DD}" read ${PATHS}
  OUTPUT_FILE "${OUT}.part"
  ERROR_VARIABLE error
  RESULT_VARIABLE status)
if(NOT status EQUAL 0 OR NOT EXISTS "${OUT}.part")
  file(REMOVE "${OUT}.part")
  message(FATAL_ERROR "dd read ${PATHS}: ${error}")
endif()
file(RENAME "${OUT}.part" "${OUT}")
