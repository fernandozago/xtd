# Headers pulled in through #include "..." are invisible to the generated IDE
# projects unless they are listed as sources. This collects them, recursively,
# starting from one translation unit.
#
#   xtd_collect_local_headers(<out-var> <source> [EXCLUDE <regex>])
#
# Only quoted includes that resolve to an existing file (relative to the including
# file, then to the source's directory) are followed.
function(xtd_collect_local_headers out_var source)
	cmake_parse_arguments(ARG "" "EXCLUDE" "" ${ARGN})

	get_filename_component(root_dir "${source}" DIRECTORY)
	set(pending "${source}")
	set(visited "")
	set(headers "")

	while(pending)
		list(POP_FRONT pending current)
		if(current IN_LIST visited)
			continue()
		endif()
		list(APPEND visited "${current}")

		get_filename_component(current_dir "${current}" DIRECTORY)
		file(STRINGS "${current}" include_lines REGEX "^[ \t]*#[ \t]*include[ \t]*\"[^\"]+\"")

		foreach(line IN LISTS include_lines)
			string(REGEX REPLACE "^[ \t]*#[ \t]*include[ \t]*\"([^\"]+)\".*$" "\\1" include_path "${line}")

			set(resolved "")
			foreach(base IN ITEMS "${current_dir}" "${root_dir}")
				if(EXISTS "${base}/${include_path}")
					get_filename_component(resolved "${base}/${include_path}" ABSOLUTE)
					break()
				endif()
			endforeach()

			if(NOT resolved OR resolved IN_LIST visited)
				continue()
			endif()
			if(ARG_EXCLUDE AND resolved MATCHES "${ARG_EXCLUDE}")
				continue()
			endif()

			list(APPEND headers "${resolved}")
			list(APPEND pending "${resolved}")
		endforeach()
	endwhile()

	list(REMOVE_DUPLICATES headers)
	set(${out_var} "${headers}" PARENT_SCOPE)
endfunction()
