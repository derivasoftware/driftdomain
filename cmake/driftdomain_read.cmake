# cmake -DDD=<dd> -DPATHS=<file.dd|dir;...> -DOUT=<ir.json> -P driftdomain_read.cmake
# The domain read by dd into its IR document (dd read prints it), written to OUT; a domain dd refuses fails the build.
get_filename_component(folder "${OUT}" DIRECTORY)
file(MAKE_DIRECTORY "${folder}")
execute_process(
  COMMAND "${DD}" read ${PATHS}
  OUTPUT_FILE "${OUT}"
  ERROR_VARIABLE error
  RESULT_VARIABLE status)
if(NOT status EQUAL 0 OR NOT EXISTS "${OUT}")
  file(REMOVE "${OUT}")
  message(FATAL_ERROR "dd read ${PATHS}: ${error}")
endif()
