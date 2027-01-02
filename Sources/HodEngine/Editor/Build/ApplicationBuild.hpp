#pragma once
#include "HodEngine/Editor/Export.hpp"

#include "HodEngine/Editor/Build/BuildJob.hpp"
#include "HodEngine/Editor/Build/DependencyWalk.hpp"
#include "HodEngine/Editor/BuildSettings.hpp"
#include "HodEngine/Editor/Cooker/Cooker.hpp"
#include "HodEngine/Editor/ProductSettings.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>

namespace hod::inline editor
{
	/// @brief The project built into an application for one platform in one config (Development, Shipping: the build config of the engine installed
	/// it is built against, see CMake/BuildConfigs.cmake, and the one its resources are cooked in), in Build/<Platform>/<Config> (see GetDirPath), as a
	/// BuildJob: its startup scene and its identity checked (on the main thread: the asset database, see CheckProductSettings), its CMakeLists
	/// generated, the assets reachable from its project settings cooked for the platform in its config (those up to date kept: the editor's own for
	/// its platform in Development, the same folder), configured in its config against the installed engine (see CMakeHelper::Configure) in
	/// Cache/Build/<platform>-<Config>, built, installed in its folders emptied first (what is delivered, the Runtime component: its executable,
	/// named as the game, its runtime files, its symbols in Development; then what is kept aside, the Symbols component, in GetSymbolsDirPath:
	/// Shipping's), its data made (Datas: the resources cooked, the project settings); for Android, its data made, then an Android Studio project,
	/// then its APK, built by the project's Gradle (see AndroidTools), its CMake included: nothing to open. By Editor::Build
	class HOD_EDITOR_API ApplicationBuild : public BuildJob
	{
	public:
		/// @param platform One of them (Platform::Windows, Platform::Android...)
		/// @param config Config::Development or Config::Shipping
		ApplicationBuild(Platform platform, Config config);

	public:
		Platform GetPlatform() const;
		Config   GetConfig() const;
		/// @brief As the users read it
		static const char* GetPlatformName(Platform platform);

		/// @brief Where an application of the project is built for one platform in one config: Build/<Platform>/<Config> (the platform as the users
		/// read it, see GetPlatformName)
		static Path GetDirPath(Platform platform, Config config);
		/// @brief Where what is kept aside of it goes, never delivered: Build/<Platform>/<Config>-Symbols, next to its folder (Shipping's symbols, a
		/// Windows PDB so far; Development keeps them next to its executable)
		static Path GetSymbolsDirPath(Platform platform, Config config);
		/// @brief What it makes once it succeeded: its folder (see GetDirPath)
		Path GetOutputPath() const;

		/// @brief Whether the engine it is built against is installed for the platform in the config (its HodEngineTargets-<config>.cmake, as
		/// HodEngineConfig.cmake checks it; Android: each ABI of its BuildSettings)
		/// @param reason Why not, as the users read it
		static bool IsInstalled(Platform platform, Config config, String& reason);

		/// @brief An APK's file name: its executable's (see ProductSettings::GetExecutableName), otherwise its identifier, then its version;
		/// "-unsigned" in Shipping, its signature to come: a phone refuses to install it
		static String GetApkFileName(const ProductSettings& settings, Config config);

		/// @brief Where the walk of what it cooks starts (see WalkDependencies): each UID written in a settings file of the folder (see
		/// ResourceRefBase::CollectUids: a ResourceRef, a SoftResourceRef, a UID), in the order of their names, the file its referrer. The startup scene
		/// among them. An asset only loaded by the code (by a UID of its own) isn't reached: not in the build
		/// @return false (with an error) if a file can't be read
		static bool CollectSettingsReferences(const Path& projectSettingsDirPath, Vector<DependencyLink>& roots);

		/// @brief What the build for platform needs of the game's identity (see ProductSettings), refused before anything is done: a name; its
		/// executable's, once made a file name, on the platforms with one (not Android: its library is the one its activity loads);
		/// its version's numbers in the 16 bits Windows has for each; on Android an identifier its applicationId and its namespace can be, a version
		/// giving a versionCode (see ProductVersion::GetAndroidVersionCode)
		/// @return Each refusal as the users read it, where to change it; empty if it can be built
		static Vector<String> CheckProductSettings(const ProductSettings& settings, Platform platform);

		/// @brief What can't be built as its BuildSettings ask, refused before anything is done: an APK without any ABI
		/// @return Each refusal as the users read it, where to change it; empty if it can be built
		static Vector<String> CheckBuildSettings(const BuildSettings& settings, Platform platform, Config config);

		/// @brief text as the content of a string resource of Android (strings.xml), read back the same: quoted (its spaces kept), what Android's
		/// strings and XML give a meaning to escaped, the control characters left out (XML can't hold them)
		static String MakeAndroidString(const String& text);

	protected:
		bool RunMainThreadSteps() override;
		void ExecuteSteps() override;

	private:
		/// @brief The application starts on it (see Application::InitWorld): refused here rather than once launched
		bool CheckStartupScene();
		/// @brief Each asset reachable from the project settings (see CollectSettingsReferences, WalkDependencies) cooked for its platform in its config
		/// (see GetCookedDirPath), unless its resource is up to date (its header: the asset's content hash, its cooker's version), as the editor's
		/// ResourceManager checks them; then its dependencies followed, read in its resource. From the files: what isn't saved isn't in it. A reference
		/// to an asset not in the project, an asset of a type not known (its plugin disabled): a warning, left out. Once cooked again, its variants of
		/// before it doesn't make anymore removed (its header not the new one's): the folder is the editor's too for its platform in Development, a
		/// resource it loads never missing meanwhile
		/// @param cooked Those with a resource now, for CopyDatas
		/// @return false (with an error each) if one couldn't be cooked
		bool Cook(Vector<UID>& cooked) const;
		/// @brief Datas emptied, then the resources of cooked copied there, each variant in its folder (Datas/<variant>/<uid>.res, as the application
		/// loads them), then the project settings
		bool CopyDatas(const Path& buildDir, const Vector<UID>& cooked) const;
		/// @brief The Android Studio project building the APK (see AndroidStudioTemplate), its identity the game's: applicationId and namespace its
		/// identifier, label its name, versionName and versionCode its version
		bool MakeAndroidStudioProject(const Path& buildDir) const;
		/// @brief The Android Studio project built by its Gradle, the APK copied in buildDir (see GetApkFileName). Development: Gradle's debug build, signed
		/// with this machine's debug key, installed as it is; Shipping: its release one, not signed
		bool BuildApk(const Path& buildDir) const;

	private:
		Platform _platform = Platform::Windows;
		Config   _config = Config::Shipping;

		// Read on the main thread (see RunMainThreadSteps)
		UID             _startupScene;
		String          _startupSceneName;
		ProductSettings _productSettings; // Copies: the next steps read them in the background
		BuildSettings   _buildSettings;

		static constexpr uint32_t NoStep = UINT32_MAX; // Not one of its platform's

		uint32_t _checkStep = NoStep;
		uint32_t _prepareStep = NoStep; // Its folders, its CMakeLists
		uint32_t _cookStep = NoStep;
		uint32_t _configureStep = NoStep;
		uint32_t _buildStep = NoStep;
		uint32_t _installStep = NoStep;
		uint32_t _datasStep = NoStep;
		uint32_t _androidStudioProjectStep = NoStep;
		uint32_t _apkStep = NoStep;
	};
}
