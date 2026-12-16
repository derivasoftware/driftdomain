# The driftspec domain for driftdomain's tests (DS-1190): domains/driftspec and mappings/driftspec.json live in
# driftspec, ds's own language; driftdomain is their generator and keeps no copy. The tests that are about ds's domain
# (the ds generator, the generated ds checks and their costs, the marks parity) read it at the driftspec commit
# driftspec.pin names: a full sha, moved by hand in a driftdomain merge request, never a branch or a version floor.
#
# DD_DRIFTSPEC_SOURCE, when set, is a driftspec checkout used as it is (working on both at once): nothing is fetched.
# Otherwise the two paths are fetched at the pin into the build tree: one commit (--depth 1), without the blobs of any
# other path (--filter=blob:none and a sparse checkout), from FLEET_GIT's driftspec (the fleet's CI, with its token)
# or from deriva's GitLab. Any step that fails stops the configure with git's reason: a test is never skipped for it.
#
# Sets DD_DRIFTSPEC, the root that holds domains/driftspec and mappings/driftspec.json.
include_guard(GLOBAL)

set(DD_DRIFTSPEC_SOURCE "" CACHE PATH "a driftspec checkout whose domain the tests read instead of the pinned one")
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../driftspec.pin" dd_driftspec_pin REGEX "^[0-9a-f]+$")
string(LENGTH "${dd_driftspec_pin}" dd_driftspec_pin_length)
if(NOT dd_driftspec_pin_length EQUAL 40)  # CMake's regular expressions have no {40}
  message(FATAL_ERROR "driftspec.pin names no full driftspec commit (40 hex): '${dd_driftspec_pin}'")
endif()

if(DD_DRIFTSPEC_SOURCE)
  set(DD_DRIFTSPEC "${DD_DRIFTSPEC_SOURCE}")
  message(STATUS "driftspec domain: the checkout ${DD_DRIFTSPEC_SOURCE} (DD_DRIFTSPEC_SOURCE), not the pin")
else()
  set(DD_DRIFTSPEC "${CMAKE_BINARY_DIR}/driftspec-${dd_driftspec_pin}")
  if(NOT EXISTS "${DD_DRIFTSPEC}/.fetched")
    set(dd_git "${FLEET_GIT}")  # fleet.cmake's, from the environment
    if(dd_git STREQUAL "")
      set(dd_git "${FLEET_GIT_DEFAULT}")
    endif()
    file(REMOVE_RECURSE "${DD_DRIFTSPEC}")
    file(MAKE_DIRECTORY "${DD_DRIFTSPEC}")
    # the checkout takes the two paths' blobs from the remote, so it is one until then; after it, the remote names
    # deriva's GitLab, so a token in FLEET_GIT stays out of the build tree
    foreach(step "init -q" "remote add origin ${dd_git}/driftspec.git"
                 "fetch -q --depth 1 --filter=blob:none origin ${dd_driftspec_pin}"
                 "sparse-checkout set --no-cone /domains/driftspec/ /mappings/driftspec.json" "checkout -q FETCH_HEAD"
                 "remote set-url origin ${FLEET_GIT_DEFAULT}/driftspec.git")
      separate_arguments(args UNIX_COMMAND "${step}")
      execute_process(COMMAND git -C "${DD_DRIFTSPEC}" ${args} RESULT_VARIABLE failed ERROR_VARIABLE said)
      if(failed)
        string(REGEX REPLACE "//[^@/]*@" "//" step "${step}")  # never a token in the log
        string(REGEX REPLACE "//[^@/]*@" "//" said "${said}")
        message(FATAL_ERROR "driftspec domain at ${dd_driftspec_pin} (driftspec.pin): git ${step} failed: ${said}")
      endif()
    endforeach()
    file(TOUCH "${DD_DRIFTSPEC}/.fetched")
  endif()
  message(STATUS "driftspec domain: driftspec ${dd_driftspec_pin} (driftspec.pin)")
endif()
foreach(needed domains/driftspec mappings/driftspec.json)
  if(NOT EXISTS "${DD_DRIFTSPEC}/${needed}")
    message(FATAL_ERROR "driftspec domain: ${DD_DRIFTSPEC} holds no ${needed}")
  endif()
endforeach()
