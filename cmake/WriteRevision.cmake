# Writes revision.h the same way update_revision.cmd does.
# Invoke with: cmake -DROOT=<source dir> -P cmake/WriteRevision.cmake

if(NOT ROOT)
    message(FATAL_ERROR "ROOT must point at the VideoRenderer source directory.")
endif()

find_program(GIT_EXECUTABLE git)
set(rev_date "0")
set(rev_hash "0")
set(rev_branch "LOCAL")
set(rev_num "0")

if(GIT_EXECUTABLE)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -c safe.directory=* log -1 --date=format:%Y.%m.%d --pretty=format:%ad
        WORKING_DIRECTORY "${ROOT}"
        OUTPUT_VARIABLE rev_date_out
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE date_rc)
    if(date_rc EQUAL 0 AND NOT rev_date_out STREQUAL "")
        set(rev_date "${rev_date_out}")
    endif()

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -c safe.directory=* log -1 --pretty=format:%h
        WORKING_DIRECTORY "${ROOT}"
        OUTPUT_VARIABLE rev_hash_out
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE hash_rc)
    if(hash_rc EQUAL 0 AND NOT rev_hash_out STREQUAL "")
        set(rev_hash "${rev_hash_out}")
    endif()

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -c safe.directory=* symbolic-ref --short HEAD
        WORKING_DIRECTORY "${ROOT}"
        OUTPUT_VARIABLE rev_branch_out
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE branch_rc)
    if(branch_rc EQUAL 0 AND NOT rev_branch_out STREQUAL "")
        set(rev_branch "${rev_branch_out}")
    endif()

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -c safe.directory=* rev-list --count HEAD
        WORKING_DIRECTORY "${ROOT}"
        OUTPUT_VARIABLE rev_num_out
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE num_rc)
    if(num_rc EQUAL 0 AND rev_num_out MATCHES "^[0-9]+$")
        set(rev_num "${rev_num_out}")
    endif()
endif()

set(contents "#pragma once
#define REV_DATE ${rev_date}
#define REV_HASH ${rev_hash}
#define REV_BRANCH ${rev_branch}
#define REV_NUM ${rev_num}
")
set(header "${ROOT}/revision.h")
if(EXISTS "${header}")
    file(READ "${header}" current)
    if(current STREQUAL contents)
        return()
    endif()
endif()
file(WRITE "${header}" "${contents}")
