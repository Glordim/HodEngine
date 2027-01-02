if(APPLE)
	project(RHI LANGUAGES CXX OBJCXX)
else()
	project(RHI LANGUAGES CXX)
endif()

set(ExcludeDirs D3d12 Metal Vulkan)
if(NOT APPLE)
	if(WIN32)
		set(HOD_RHI_API "Vulkan" CACHE STRING "Graphics API used by the RHI on Windows (Vulkan or D3D12)")
		set_property(CACHE HOD_RHI_API PROPERTY STRINGS Vulkan D3D12)
	else()
		set(HOD_RHI_API "Vulkan")
	endif()

	if(HOD_RHI_API STREQUAL "D3D12")
		set(API D3D12)
		set(API_DIR D3d12)
		set(RHI_DEFINE "RHI_D3D12")
	elseif(HOD_RHI_API STREQUAL "Vulkan")
		set(API Vulkan)
		set(API_DIR Vulkan)
		set(RHI_DEFINE "RHI_VULKAN")
	else()
		message(FATAL_ERROR "Unknown HOD_RHI_API '${HOD_RHI_API}' (expected Vulkan or D3D12)")
	endif()
else()
	set(API Metal)
	set(API_DIR Metal)
	set(RHI_DEFINE "RHI_METAL")
endif()
list(REMOVE_ITEM ExcludeDirs ${API_DIR})

CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes EXCLUDES ${ExcludeDirs})

assign_source_group(${Srcs})
set_source_files_properties(Metal/MetalCpp.cpp PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON) #Build SingleFileHeader lib with Implementation define separatly

add_library(RHI ${LIB_TYPE} ${Srcs} ${Includes})
add_library(HodEngine::RHI ALIAS RHI)
set_target_properties(RHI PROPERTIES
	FOLDER "HodEngine"
	HOD_RHI_BACKEND ${API} # read by the modules embedding shaders for the selected backend
)

target_include_directories(RHI PUBLIC 
	$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Sources>
	$<INSTALL_INTERFACE:include>
)
target_precompile_headers(RHI PRIVATE $<$<COMPILE_LANGUAGE:CXX>:"${CMAKE_CURRENT_SOURCE_DIR}/Pch.hpp">)

target_link_libraries(RHI
	PUBLIC Core Math Window
)

if(API STREQUAL Vulkan)
	target_link_libraries(RHI PRIVATE Vulkan::Vulkan GPUOpen::VulkanMemoryAllocator)
	target_compile_definitions(RHI PRIVATE VMA_VULKAN_VERSION=1001000)
elseif(API STREQUAL Metal)
	find_library(QUARTZCORE_LIBRARY QuartzCore)
	find_library(METAL_LIBRARY Metal)
	target_link_libraries(RHI PRIVATE MetalCpp::MetalCpp ${QUARTZCORE_LIBRARY} ${METAL_LIBRARY})
elseif(API STREQUAL D3D12)
	target_link_libraries(RHI PRIVATE "d3d12.lib" "DXGI.lib")
	target_compile_options(RHI PRIVATE /clang:-Wno-language-extension-token)
endif()

if(APPLE)
	# Each .mm file auto-links libobjc via an embedded linker directive;
	# with several .mm files in this target, Xcode's linker sees "-lobjc"
	# more than once and warns. CMP0156 doesn't cover this (it only
	# de-duplicates libraries CMake itself puts on the link line).
	target_link_options(RHI PRIVATE "-Wl,-no_warn_duplicate_libraries")
endif()

# The validation layers (Vulkan's, D3D12's debug layer) compiled in every config but Shipping (see CMake/BuildConfigs.cmake), on when asked
# (RhiDevice::InitInfo: a game whose BuildSettings do, a program launched with --EnableRhiValidationLayers, the renderer's tests): Vulkan's next to the libraries (the
# editor, the tests) and installed with the engine, deployed next to a game's executable by hod_deploy_runtime_files when its BuildSettings ask
# for it (Android: in the jniLibs of its config, packaged by Gradle)
target_compile_definitions(RHI PRIVATE $<$<NOT:$<CONFIG:Shipping>>:RHI_ENABLE_VALIDATION_LAYER>)
if(API STREQUAL Vulkan)
	set(_validationLayerFiles ${VULKAN_KHRONOS_VALIDATION_LAYER_LIB})
	if (NOT ANDROID)
		list(APPEND _validationLayerFiles ${VULKAN_KHRONOS_VALIDATION_LAYER_JSON})
	endif()
	add_custom_command(
		TARGET RHI POST_BUILD
		COMMAND "$<IF:$<CONFIG:Shipping>,${CMAKE_COMMAND};-E;true,${CMAKE_COMMAND};-E;make_directory;$<TARGET_FILE_DIR:RHI>/ValidationLayers>"
		COMMAND "$<IF:$<CONFIG:Shipping>,${CMAKE_COMMAND};-E;true,${CMAKE_COMMAND};-E;copy_if_different;${_validationLayerFiles};$<TARGET_FILE_DIR:RHI>/ValidationLayers/>"
		COMMAND_EXPAND_LISTS
		COMMENT "Copying the validation layer to the output directory (not in Shipping)"
	)
	if (ANDROID)
		install(FILES ${_validationLayerFiles}
			DESTINATION "platforms/${HOD_PLATFORM_NAME}/jniLibs/$<CONFIG>/${HOD_ABI_NAME}"
			CONFIGURATIONS Debug Development
		)
	else()
		install(FILES ${_validationLayerFiles}
			DESTINATION "${HOD_PLATFORM_SUBDIR}/deps/ValidationLayers"
			CONFIGURATIONS Debug Development
		)
	endif()
	unset(_validationLayerFiles)
endif()

target_compile_definitions(RHI PUBLIC ${HOD_PLATFORM_DEFINE} PRIVATE ${RHI_DEFINE})
if(NOT BUILD_SHARED_LIBS)
	target_compile_definitions(RHI PUBLIC HOD_RHI_STATIC)
else()
	target_compile_definitions(RHI PRIVATE HOD_RHI_EXPORT)
endif()

hod_install_lib(RHI)
