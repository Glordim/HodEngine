set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include("${CMAKE_CURRENT_LIST_DIR}/BuildConfigs.cmake") # Debug, Development, Shipping: their flags

set(HOD_PLATFORM_SUBDIR "platforms/${HOD_PLATFORM_NAME}/${HOD_ABI_NAME}")

if(BUILD_SHARED_LIBS)
	set(HOD_LIB_TYPE_SUBDIR "shared")
else()
	set(HOD_LIB_TYPE_SUBDIR "static")
endif()

set(HOD_BIN_DIR "${CMAKE_BINARY_DIR}/Output/${HOD_PLATFORM_SUBDIR}/${HOD_LIB_TYPE_SUBDIR}/bin")
set(HOD_LIB_DIR "${CMAKE_BINARY_DIR}/Output/${HOD_PLATFORM_SUBDIR}/${HOD_LIB_TYPE_SUBDIR}/lib")

if(HOD_IS_MULTI_CONFIG) # Its configs, see BuildConfigs.cmake
	foreach(OUTPUTCONFIG ${CMAKE_CONFIGURATION_TYPES})
		string(TOUPPER ${OUTPUTCONFIG} OUTPUTCONFIG_UPPER)
		set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${OUTPUTCONFIG_UPPER} ${HOD_BIN_DIR}/${OUTPUTCONFIG})
		set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${OUTPUTCONFIG_UPPER} ${HOD_BIN_DIR}/${OUTPUTCONFIG})
		set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${OUTPUTCONFIG_UPPER} ${HOD_LIB_DIR}/${OUTPUTCONFIG})
	endforeach()
else()
	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${HOD_BIN_DIR})
	set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${HOD_BIN_DIR})
	set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${HOD_LIB_DIR})
endif()

if(MSVC)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL" CACHE STRING "" FORCE)
endif()

# The libraries of each config in their folder, side by side (lib/<config>), each config's targets in its file (HodEngineTargets-<config>.cmake),
# a project taking those of its own config (see HodEngineConfig.cmake). CONFIGURATIONS <config>...: its library installed in those configs
# only, absent from the targets of the others (ImGui: not in Shipping); its headers in every config, the include folder being theirs
function(hod_install_lib TARGET_NAME)
	cmake_parse_arguments(PARSE_ARGV 1 _hodInstall "" "" "CONFIGURATIONS")
	set(_configurations)
	if(_hodInstall_CONFIGURATIONS)
		set(_configurations CONFIGURATIONS ${_hodInstall_CONFIGURATIONS})
	endif()
	install(TARGETS ${TARGET_NAME}
		EXPORT HodEngineTargets
		${_configurations}
		LIBRARY DESTINATION "${HOD_PLATFORM_SUBDIR}/${HOD_LIB_TYPE_SUBDIR}/lib/$<CONFIG>"
		ARCHIVE DESTINATION "${HOD_PLATFORM_SUBDIR}/${HOD_LIB_TYPE_SUBDIR}/lib/$<CONFIG>"
		RUNTIME DESTINATION "${HOD_PLATFORM_SUBDIR}/${HOD_LIB_TYPE_SUBDIR}/bin"
	)
	install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
		DESTINATION "include/HodEngine/${TARGET_NAME}"
		FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h" PATTERN "*.inl" PATTERN "*.tpp"
		PATTERN "Pch.hpp" EXCLUDE
	)
endfunction()

# The manifest of an engine plugin (see PluginManifest in Editor/Plugins/PluginGraph.hpp), copied to <bin>/Plugins/<PluginName>.json where
# the editor reads them, when target is built. Shared builds only: the editor's (an application build links the runtime modules the editor chose)
function(hod_plugin_manifest target pluginName manifestPath)
	if(NOT BUILD_SHARED_LIBS)
		return()
	endif()
	set(_output "${HOD_BIN_DIR}/Plugins/${pluginName}.json")
	add_custom_command(OUTPUT "${_output}"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${manifestPath}" "${_output}"
		DEPENDS "${manifestPath}"
		COMMENT "Plugin manifest ${pluginName}"
	)
	add_custom_target(${target}PluginManifest DEPENDS "${_output}")
	set_target_properties(${target}PluginManifest PROPERTIES FOLDER "HodEngine/Manifests")
	add_dependencies(${target} ${target}PluginManifest)
	install(FILES "${manifestPath}"
		DESTINATION "${HOD_PLATFORM_SUBDIR}/${HOD_LIB_TYPE_SUBDIR}/bin/Plugins"
		RENAME "${pluginName}.json"
	)
endfunction()

function(CollectSourceFiles ProjectSourceDir SourcesVar IncludesVar)

	cmake_parse_arguments(PARSED_ARGS "" "" "EXCLUDES" ${ARGN})

	if (APPLE)
		file(GLOB_RECURSE Sources
			"${ProjectSourceDir}/*.cpp"
			"${ProjectSourceDir}/*.mm"
			"${ProjectSourceDir}/*.hpp"
			"${ProjectSourceDir}/*.inl"
			"${ProjectSourceDir}/*.h"
		)
	else()
		file(GLOB_RECURSE Sources
			"${ProjectSourceDir}/*.cpp"
			"${ProjectSourceDir}/*.hpp"
			"${ProjectSourceDir}/*.inl"
			"${ProjectSourceDir}/*.h"
		)
	endif()

	if(PARSED_ARGS_EXCLUDES)
		foreach(Exclude ${PARSED_ARGS_EXCLUDES})
			#message(Exclude:${Exclude})
			foreach(item ${Sources})
				if(item MATCHES ${Exclude})
					list(REMOVE_ITEM Sources ${item})
					#message(Remove:${item})
				endif()
			endforeach()
		endforeach()
	endif()

	foreach(item ${Sources})
		if(${item} MATCHES "[^/]+\\.[^/]+\\.cpp$") # Foo.windows.cpp: the file name only (a folder above may have a dot)
			list(REMOVE_ITEM Sources ${item})
		endif()
	endforeach()

	set(PlatformDirs Windows MacOs Linux Android IOS)
	if(HOD_PLATFORM_WINDOWS)
		list(REMOVE_ITEM PlatformDirs Windows)
	elseif(HOD_PLATFORM_MACOS)
		list(REMOVE_ITEM PlatformDirs MacOs)
	elseif(HOD_PLATFORM_LINUX)
		list(REMOVE_ITEM PlatformDirs Linux)
	elseif(HOD_PLATFORM_ANDROID)
		list(REMOVE_ITEM PlatformDirs Android)
	elseif(HOD_PLATFORM_IOS)
		list(REMOVE_ITEM PlatformDirs IOS)
	endif()

	foreach(item ${Sources})
		set(shouldRemove FALSE)
		file(RELATIVE_PATH relative_item "${ProjectSourceDir}" "${item}") # The folders inside only (a project may be in a folder named Android)
		string(TOLOWER ${relative_item} lower_item)

		foreach(platform ${PlatformDirs})
			string(TOLOWER ${platform} lower_platform)
			if(${lower_item} MATCHES "(/|^)(${lower_platform})(/|$)")
				set(shouldRemove TRUE)
				break()
			endif()
		endforeach()

		if(shouldRemove)
			#message(Exclude:${item})
			list(REMOVE_ITEM Sources ${item})
		endif()
	endforeach()

	if(WIN32)
		file(GLOB_RECURSE PlatformSources
			"${ProjectSourceDir}/*.windows.cpp"
		)
	elseif(APPLE)
		file(GLOB_RECURSE PlatformSources
			"${ProjectSourceDir}/*.macos.cpp"
		)
	elseif (ANDROID)
		file(GLOB_RECURSE PlatformSources
			"${ProjectSourceDir}/*.android.cpp"
		)
	else()
		file(GLOB_RECURSE PlatformSources
			"${ProjectSourceDir}/*.linux.cpp"
		)
	endif()

	set(${SourcesVar} ${Sources} ${PlatformSources} PARENT_SCOPE)

	file(GLOB_RECURSE Includes
		"${ProjectSourceDir}/*.hpp"
		"${ProjectSourceDir}/*.inl"
		"${ProjectSourceDir}/*.h"
	)
	set(${IncludesVar} ${Includes} PARENT_SCOPE)
endfunction()

macro(hod_target_natvis target)
	if(WIN32)
		file(GLOB_RECURSE _natvis_files "${CMAKE_CURRENT_SOURCE_DIR}/*.natvis")
		foreach(_natvis ${_natvis_files})
			target_link_options(${target} PRIVATE "/NATVIS:${_natvis}")
		endforeach()
		unset(_natvis_files)
		unset(_natvis)
	endif()
endmacro()

function(assign_source_group)
	foreach(_source IN ITEMS ${ARGN})
		if (IS_ABSOLUTE "${_source}")
			file(RELATIVE_PATH _source_rel "${CMAKE_CURRENT_SOURCE_DIR}" "${_source}")
		else()
			set(_source_rel "${_source}")
		endif()
		get_filename_component(_source_path "${_source_rel}" PATH)
		string(REPLACE "/" "\\" _source_path_msvc "${_source_path}")
		source_group("${_source_path_msvc}" FILES "${_source_rel}")
	endforeach()
endfunction(assign_source_group)

# Ad-hoc code-sign a macOS target with the get-task-allow entitlement so
# debuggers/profilers (lldb, Instruments) are allowed to attach to it.
# Do NOT apply this to targets that get notarized/distributed.
# Skipped under the Xcode generator: Xcode signs bundles itself as a native
# build step (and already grants get-task-allow for Debug launches from
# Xcode), and our POST_BUILD codesign would race with / be overwritten by it.
function(hod_enable_task_for_pid target)
	if(APPLE AND NOT CMAKE_GENERATOR STREQUAL "Xcode")
		add_custom_command(TARGET ${target} POST_BUILD
			COMMAND codesign -s - --entitlements "${CMAKE_SOURCE_DIR}/CMake/entitlements-debug.plist" -f
				"$<IF:$<BOOL:$<TARGET_PROPERTY:${target},MACOSX_BUNDLE>>,$<TARGET_BUNDLE_DIR:${target}>,$<TARGET_FILE:${target}>>"
			COMMENT "Ad-hoc signing ${target} with get-task-allow entitlement"
			VERBATIM
		)
	endif()
endfunction()

function(add_force_load_libs target)
	if (APPLE)
		foreach(lib IN LISTS ARGN)
			# Add the force_load flag for each library
			target_link_libraries(${target} PRIVATE ${lib})
			target_link_options(${target} PRIVATE "-Wl,-force_load,$<TARGET_FILE:${lib}>")
		endforeach()
	elseif (UNIX)
		# For Unix-like systems (Linux)
		set_property(TARGET ${target} APPEND PROPERTY LINK_FLAGS "-Wl,--whole-archive -Wl,--start-group")
		foreach(lib IN LISTS ARGN)
			target_link_libraries(${target} PRIVATE ${lib})
		endforeach()
		set_property(TARGET ${target} APPEND PROPERTY LINK_FLAGS "-Wl,--end-group -Wl,--no-whole-archive")
	else()
		foreach(lib IN LISTS ARGN)
			target_link_libraries(${target} PRIVATE ${lib})
		endforeach()
		#message(FATAL_ERROR "force_load is not supported on this platform.")
	endif()
endfunction()
