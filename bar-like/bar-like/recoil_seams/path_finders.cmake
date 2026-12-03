# Recoil keeps each of its path finders in a directory of its own under rts/Sim/Path/, and the
# drawer of a path finder in rts/Rendering/, in the file named after that directory with
# PathDrawer.cpp behind the name. bar-like has the path finders that recoil/Sim/Path/ holds a
# directory of. This file takes the source files of every other path finder, and its drawer,
# out of the targets of Recoil's build, so that they are neither compiled nor linked. The
# makefile has Recoil's build read this file while it is configured. 02-12-2026

set(BL_PATH_FINDERS "${CMAKE_SOURCE_DIR}/rts/Sim/Path")
set(BL_PATH_DRAWERS "${CMAKE_SOURCE_DIR}/rts/Rendering")
set(BL_OUR_FINDERS  "${CMAKE_CURRENT_LIST_DIR}/../recoil/Sim/Path")

# Sets `result` to the names of the path finders of Recoil that bar-like does not have.
# 02-12-2026
#   bl_absent_path_finders(<result>)
function(bl_absent_path_finders result)
    file(GLOB names RELATIVE "${BL_PATH_FINDERS}" "${BL_PATH_FINDERS}/*")
    set(absent "")
    foreach(name IN LISTS names)
        if(IS_DIRECTORY "${BL_PATH_FINDERS}/${name}"
                AND NOT IS_DIRECTORY "${BL_OUR_FINDERS}/${name}")
            list(APPEND absent "${name}")
        endif()
    endforeach()
    set(${result} "${absent}" PARENT_SCOPE)
endfunction()

# Sets `result` to TRUE when a source file is a file of one of the named path finders or the
# drawer of one, and to FALSE otherwise. 02-12-2026
#   bl_is_of_path_finder(<result> <source file> <name>...)
function(bl_is_of_path_finder result source)
    set(${result} FALSE PARENT_SCOPE)
    foreach(name IN LISTS ARGN)
        set(directory "${BL_PATH_FINDERS}/${name}")
        cmake_path(IS_PREFIX directory "${source}" inside)
        if(inside OR source STREQUAL "${BL_PATH_DRAWERS}/${name}PathDrawer.cpp")
            set(${result} TRUE PARENT_SCOPE)
        endif()
    endforeach()
endfunction()

# Takes the source files of the named path finders and their drawers out of one target. A
# target that has none of them is left as it is. 02-12-2026
#   bl_drop_path_finders(<target> <name>...)
function(bl_drop_path_finders target)
    get_target_property(sources ${target} SOURCES)
    if(NOT sources)
        return()
    endif()
    set(kept "")
    foreach(source IN LISTS sources)
        bl_is_of_path_finder(dropped "${source}" ${ARGN})
        if(NOT dropped)
            list(APPEND kept "${source}")
        endif()
    endforeach()
    if(NOT "${kept}" STREQUAL "${sources}")
        set_property(TARGET ${target} PROPERTY SOURCES "${kept}")
    endif()
endfunction()

# Takes the source files of the named path finders and their drawers out of every target that
# a directory of Recoil's build makes, and out of the targets of the directories under it.
# 02-12-2026
#   bl_drop_path_finders_under(<directory> <name>...)
function(bl_drop_path_finders_under directory)
    get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS targets)
        bl_drop_path_finders(${target} ${ARGN})
    endforeach()
    get_property(below DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(subdirectory IN LISTS below)
        bl_drop_path_finders_under("${subdirectory}" ${ARGN})
    endforeach()
endfunction()

# Takes the path finders that bar-like does not have out of the whole of Recoil's build, and
# says in the output of the configuring which ones they were. 02-12-2026
#   bl_drop_absent_path_finders()
function(bl_drop_absent_path_finders)
    bl_absent_path_finders(absent)
    bl_drop_path_finders_under("${CMAKE_SOURCE_DIR}" ${absent})
    message(STATUS "bar-like leaves these path finders of Recoil out of the build: ${absent}")
endfunction()

# The targets exist only after Recoil's build lists were read to the end, so the call waits
# until then. 02-12-2026
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL bl_drop_absent_path_finders)
