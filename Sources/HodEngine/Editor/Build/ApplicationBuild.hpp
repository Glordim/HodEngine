#pragma once
#include "HodEngine/Editor/Export.hpp"

#include "HodEngine/Editor/Build/BuildJob.hpp"
#include "HodEngine/Editor/Build/DependencyWalk.hpp"
#include "HodEngine/Editor/Cooker/Cooker.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>

namespace hod::inline editor
{
	/// @brief The project built into an application for one platform, in its Build folder (see Project::GetBuildDirPath), as a BuildJob: its startup
	/// scene checked (on the main thread: the asset database), its CMakeLists generated, the assets reachable from its project settings cooked for the
	/// platform in Shipping (those up to date kept), configured in Shipping against the installed engine (see CMakeHelper::Configure), built, installed (its
	/// executable), its data made (Datas: the resources cooked, the project settings); for Android, its data made then an Android Studio project,
	/// built by Android Studio. By Editor::Build
	class HOD_EDITOR_API ApplicationBuild : public BuildJob
	{
	public:
		/// @param platform One of them (Platform::Windows, Platform::Android...)
		explicit ApplicationBuild(Platform platform);

	public:
		Platform           GetPlatform() const;
		/// @brief As the users read it
		static const char* GetPlatformName(Platform platform);

		/// @brief What it makes once it succeeded: the Build folder, its Android Studio project for Android
		Path GetOutputPath() const;

		/// @brief Where the walk of what it cooks starts (see WalkDependencies): each UID written in a settings file of the folder (see
		/// ResourceRefBase::CollectUids: a ResourceRef, a SoftResourceRef, a UID), in the order of their names, the file its referrer. The startup scene
		/// among them. An asset only loaded by the code (by a UID of its own) isn't reached: not in the build
		/// @return false (with an error) if a file can't be read
		static bool CollectSettingsReferences(const Path& projectSettingsDirPath, Vector<DependencyLink>& roots);

	protected:
		bool RunMainThreadSteps() override;
		void ExecuteSteps() override;

	private:
		/// @brief The application starts on it (see Application::InitWorld): refused here rather than once launched
		bool        CheckStartupScene();
		/// @brief Each asset reachable from the project settings (see CollectSettingsReferences, WalkDependencies) cooked for its platform in Shipping (see
		/// GetCookedDirPath), unless its resource is up to date (its header: the asset's content hash, its cooker's version), as the editor's
		/// ResourceManager checks them; then its dependencies followed, read in its resource. From the files: what isn't saved isn't in it. A reference
		/// to an asset not in the project, an asset of a type not known (its plugin disabled): a warning, left out
		/// @param cooked Those with a resource now, for CopyDatas
		/// @return false (with an error each) if one couldn't be cooked
		bool        Cook(Vector<UID>& cooked) const;
		/// @brief Datas emptied, then the resources of cooked copied there, each variant in its folder (Datas/<variant>/<uid>.res, as the application
		/// loads them), then the project settings
		bool        CopyDatas(const Path& buildDir, const Vector<UID>& cooked) const;
		static bool MakeAndroidStudioProject(const Path& buildDir);

	private:
		Platform _platform = Platform::Windows;

		// Read on the main thread (see CheckStartupScene)
		UID    _startupScene;
		String _startupSceneName;

		static constexpr uint32_t NoStep = UINT32_MAX; // Not one of its platform's

		uint32_t _checkStep = NoStep;
		uint32_t _prepareStep = NoStep; // Its folders, its CMakeLists
		uint32_t _cookStep = NoStep;
		uint32_t _configureStep = NoStep;
		uint32_t _buildStep = NoStep;
		uint32_t _installStep = NoStep;
		uint32_t _datasStep = NoStep;
		uint32_t _androidStudioProjectStep = NoStep;
	};
}
