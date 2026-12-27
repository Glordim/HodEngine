include(EmbedInSource)
include(EmbedShader)

if(APPLE)
	project(ImGui LANGUAGES CXX OBJCXX)
else()
	project(ImGui LANGUAGES CXX)
endif()

CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes EXCLUDES "imgui_impl_.*\\.(cpp|mm)$")

file(GLOB_RECURSE ShaderSources "${PROJECT_SOURCE_DIR}/Shader/*.slang")

get_target_property(SHADER_TARGET_API RHI HOD_RHI_BACKEND)
set(GENERATED_DIR ${PROJECT_BINARY_DIR}/Generated)
set(SHADER_TMP_DIR ${PROJECT_BINARY_DIR}/ShaderTmp)
set(SHADER_OUTPUT_DIR ${GENERATED_DIR}/Shader)
set(SHADER_CPP_TEMPLATE ${PROJECT_SOURCE_DIR}/EmbedInSourceTemplate/ShaderSourceFileTemplate.cpp.in)
set(SHADER_HPP_TEMPLATE ${PROJECT_SOURCE_DIR}/EmbedInSourceTemplate/ShaderSourceFileTemplate.hpp.in)
set(SHADER_CONFIG Debug)

set(GENERATED_SHADER_CPPS "")
set(GENERATED_SHADER_HPPS "")
EmbedShaders(ShaderSources ${SHADER_TARGET_API} ${SHADER_CONFIG} ${SHADER_CPP_TEMPLATE} ${SHADER_HPP_TEMPLATE} ${SHADER_OUTPUT_DIR} ${SHADER_TMP_DIR} GENERATED_SHADER_CPPS GENERATED_SHADER_HPPS)
list(APPEND Srcs ${GENERATED_SHADER_CPPS})
list(APPEND Includes ${GENERATED_SHADER_HPPS})

EmbedBinaryInSource("Font/MaterialDesignIcons.ttf"
	${PROJECT_SOURCE_DIR}/EmbedInSourceTemplate/BinarySourceFileTemplate.hpp.in
	${PROJECT_SOURCE_DIR}/EmbedInSourceTemplate/BinarySourceFileTemplate.cpp.in
	${GENERATED_DIR}/Font
	GeneratedFileH
	GeneratedFileCPP
)
list(APPEND Srcs ${GeneratedFileH})
list(APPEND Includes ${GeneratedFileH})
list(APPEND Srcs ${GeneratedFileCPP})

EmbedBinaryInSource("Font/Roboto-Regular.ttf"
	${PROJECT_SOURCE_DIR}/EmbedInSourceTemplate/BinarySourceFileTemplate.hpp.in
	${PROJECT_SOURCE_DIR}/EmbedInSourceTemplate/BinarySourceFileTemplate.cpp.in
	${GENERATED_DIR}/Font
	GeneratedFileH
	GeneratedFileCPP
)
list(APPEND Srcs ${GeneratedFileH})
list(APPEND Includes ${GeneratedFileH})
list(APPEND Srcs ${GeneratedFileCPP})

assign_source_group(${Srcs}) # for VS

add_library(ImGui ${LIB_TYPE} ${Srcs} ${Includes})
add_library(HodEngine::ImGui ALIAS ImGui)
set_target_properties(ImGui PROPERTIES
	FOLDER "HodEngine"
)
# In every config but Shipping (see Application): not built in Shipping, where nothing links it (a value per config: single-config generators
# and Ninja Multi-Config only, the others still build it), nor installed (below)
if(NOT HOD_IS_MULTI_CONFIG OR CMAKE_GENERATOR STREQUAL "Ninja Multi-Config")
	set_target_properties(ImGui PROPERTIES EXCLUDE_FROM_ALL $<CONFIG:Shipping>)
endif()

target_include_directories(ImGui PUBLIC
	$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Sources>
	$<INSTALL_INTERFACE:include>
	PRIVATE ${GENERATED_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(ImGui SYSTEM PRIVATE "DearImGui")

if (APPLE)
	# ImGuiManager.cpp includes DearImGui/imgui_impl_osx.h through the PUBLIC
	# "HodEngine/ImGui/DearImGui/..." path, which does not go through the
	# SYSTEM-marked "DearImGui" include dir above, so the vendored header's
	# use of the _Nullable/_Nonnull Clang extension still triggers -Wpedantic.
	set_source_files_properties(ImGuiManager.cpp PROPERTIES COMPILE_OPTIONS "-Wno-nullability-extension")
endif()
target_precompile_headers(ImGui PRIVATE $<$<COMPILE_LANGUAGE:CXX>:"${CMAKE_CURRENT_SOURCE_DIR}/Pch.hpp">)

if (APPLE)
	target_link_libraries(ImGui PRIVATE "-framework GameController" "-framework AppKit")
endif()

target_link_libraries(ImGui
	PUBLIC Core Math Renderer Window
	PRIVATE Freetype::Freetype
)

target_compile_definitions(ImGui PUBLIC ${HOD_PLATFORM_DEFINE})
if(NOT BUILD_SHARED_LIBS)
	target_compile_definitions(ImGui PUBLIC HOD_IMGUI_STATIC)
else()
	target_compile_definitions(ImGui PRIVATE HOD_IMGUI_EXPORT)
endif()

hod_install_lib(ImGui CONFIGURATIONS Debug Development) # Not in Shipping, its headers installed all the same
