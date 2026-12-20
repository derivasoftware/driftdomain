# cmake-format: off
# fleet.cmake: how a drift repository takes its C++ dependencies (DDEV-1571, the cpp-packages study).
#
# fleet_package(<name> [PUBLIC <git url> PIN <tag or commit>]): a library of the fleet.
#   1. FETCHCONTENT_SOURCE_DIR_<NAME>, when set, wins: flota provision points it at the copy of the same
#      change on this machine, else at the trunk's checkout. Nothing is fetched.
#   2. With FLEET_GIT set (the fleet's CI sets it, ci-templates' cpp.yml), its repository under FLEET_GIT:
#      on the branch of the same change when the repository has one, else at its PIN (DS-1352: main moved
#      every consumer's build under it at each merge), else on main when it declares none. The change is
#      FLEET_CHANGE, or the merge request's source branch in GitLab CI: a change across repositories uses
#      the same branch name in each.
#   3. Otherwise, given PUBLIC and PIN, the repository PUBLIC names at that pin: what anyone builds outside
#      the fleet's CI, and CI's cpp-pinned job (DS-1018). The fleet is taken from deriva's GitLab (the
#      Owner, 2026-12-09: repositories on GitLab use GitLab). The pin moves at a release. Without them, the
#      fleet's GitLab, as in 2.
#   FLEET_PINNED, when set with FLEET_GIT, takes the library under FLEET_GIT at its PIN even when the change
#      has a branch there: CI's cpp-pinned builds what anyone outside CI builds, with the job token (DS-1018).
#   FLEET_TRUNK, when set with FLEET_GIT, takes the library on main, neither the change's branch nor its PIN:
#      CI's cpp-core-main warns of what the next pin will break, without blocking (DS-1352).
#
# third_party(<name> VERSION <v> ARCHIVE <file> SHA256 <hash> ORIGIN <url>): a library from outside the fleet,
#   pinned by version and hash. With FLEET_REGISTRY set it comes from the group's generic package registry,
#   at <FLEET_REGISTRY>/<name>/<v>/<file>, so CI never reaches the internet; without it, from its ORIGIN,
#   checked against the same hash. FETCHCONTENT_SOURCE_DIR_<NAME> builds it from a checkout, offline.
#   It only declares: the first declaration of a name wins, so a library the fleet's lower layers also pin
#   is taken at this pin, and whoever uses it makes it available.
#
# This file is the same in every repository of the fleet that builds C++.
# cmake-format: on
include_guard(GLOBAL)
include(FetchContent)

set(FLEET_GIT
    "$ENV{FLEET_GIT}"
    CACHE
      STRING
      "where the fleet's repositories are cloned from; empty takes a public pin when there is one"
)
set(FLEET_GIT_DEFAULT "https://gitlab.semantiqa.dev/deriva/drift")
set(FLEET_PINNED
    "$ENV{FLEET_PINNED}"
    CACHE
      STRING
      "set: under FLEET_GIT, each library at its PIN, not the change's branch")
set(FLEET_TRUNK
    "$ENV{FLEET_TRUNK}"
    CACHE STRING "set: under FLEET_GIT, each library on main, not at its PIN")
set(FLEET_REGISTRY
    "$ENV{FLEET_REGISTRY}"
    CACHE STRING "the generic package registry of third-party archives")

function(fleet_package name)
  cmake_parse_arguments(PARSE_ARGV 1 fp "" "PUBLIC;PIN" "")
  if((fp_PUBLIC AND NOT fp_PIN) OR (fp_PIN AND NOT fp_PUBLIC))
    message(FATAL_ERROR "fleet_package(${name}): PUBLIC and PIN go together")
  endif()
  string(TOUPPER "${name}" up)
  if(FETCHCONTENT_SOURCE_DIR_${up})
    set(origin "local copy ${FETCHCONTENT_SOURCE_DIR_${up}}")
    FetchContent_Declare(${name} SOURCE_DIR "${FETCHCONTENT_SOURCE_DIR_${up}}")
  elseif(FLEET_GIT STREQUAL "" AND fp_PUBLIC)
    # a commit is fetched whole (a shallow clone reaches a branch or a tag only)
    set(shallow TRUE)
    if(fp_PIN MATCHES "^[0-9a-f]+$")
      set(shallow FALSE)
    endif()
    set(origin "${fp_PUBLIC} @ ${fp_PIN} (pinned)")
    FetchContent_Declare(
      ${name}
      GIT_REPOSITORY "${fp_PUBLIC}"
      GIT_TAG "${fp_PIN}"
      GIT_SHALLOW ${shallow})
  else()
    set(git "${FLEET_GIT}")
    if(git STREQUAL "")
      set(git "${FLEET_GIT_DEFAULT}")
    endif()
    set(repo "${git}/${name}.git")
    set(change "$ENV{FLEET_CHANGE}")
    if(change STREQUAL "")
      set(change "$ENV{CI_MERGE_REQUEST_SOURCE_BRANCH_NAME}")
    endif()
    if(FLEET_PINNED AND FLEET_TRUNK)
      message(
        FATAL_ERROR
          "fleet_package(${name}): FLEET_PINNED and FLEET_TRUNK exclude each other"
      )
    endif()
    set(ref main)
    set(paired FALSE)
    if(NOT change STREQUAL "" AND NOT FLEET_TRUNK)
      execute_process(
        COMMAND git ls-remote --heads "${repo}" "${change}"
        OUTPUT_VARIABLE heads
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE rc)
      if(rc EQUAL 0 AND NOT heads STREQUAL "")
        set(ref "${change}")
        set(paired TRUE)
      endif()
    endif()
    set(origin "${repo} @ ${ref}")
    if(paired)
      set(origin "${origin} (the change's branch)")
    elseif(FLEET_TRUNK)
      set(origin "${origin} (trunk)")
    endif()
    set(shallow TRUE)
    if(fp_PIN
       AND NOT FLEET_TRUNK
       AND (FLEET_PINNED OR NOT paired))
      set(ref "${fp_PIN}")
      set(origin "${repo} @ ${ref} (pinned)")
      if(fp_PIN MATCHES "^[0-9a-f]+$")
        set(shallow FALSE)
      endif()
    endif()
    FetchContent_Declare(
      ${name}
      GIT_REPOSITORY "${repo}"
      GIT_TAG "${ref}"
      GIT_SHALLOW ${shallow})
  endif()
  FetchContent_MakeAvailable(${name})
  message(STATUS "fleet: ${name} from ${origin}")
endfunction()

function(third_party name)
  cmake_parse_arguments(PARSE_ARGV 1 tp "" "VERSION;ARCHIVE;SHA256;ORIGIN" "")
  foreach(key VERSION ARCHIVE SHA256 ORIGIN)
    if(NOT tp_${key})
      message(FATAL_ERROR "third_party(${name}): ${key} is required")
    endif()
  endforeach()
  # the registry is private: in a CI job its download carries the job token, as
  # ci-templates' cpp.yml says
  set(auth "")
  if(FLEET_REGISTRY)
    set(url "${FLEET_REGISTRY}/${name}/${tp_VERSION}/${tp_ARCHIVE}")
    if(DEFINED ENV{CI_JOB_TOKEN})
      set(auth HTTP_HEADER "JOB-TOKEN: $ENV{CI_JOB_TOKEN}")
    endif()
  else()
    set(url "${tp_ORIGIN}")
  endif()
  FetchContent_Declare(
    ${name}
    URL "${url}"
    URL_HASH SHA256=${tp_SHA256}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE ${auth})
  string(TOUPPER "${name}" up)
  if(FETCHCONTENT_SOURCE_DIR_${up})
    message(
      STATUS
        "third party: ${name} ${tp_VERSION} from local copy ${FETCHCONTENT_SOURCE_DIR_${up}}"
    )
  else()
    message(STATUS "third party: ${name} ${tp_VERSION} from ${url}")
  endif()
endfunction()
