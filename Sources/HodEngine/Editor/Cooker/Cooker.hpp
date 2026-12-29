#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/Stream/SpillStream.hpp>
#include <HodEngine/Core/Stream/CompressionStream.hpp>
#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceVariant.hpp>

#include <cstdint>
#include <string_view>
#include <type_traits>

#undef max

namespace hod::inline core
{
	class DocumentNode;
}

namespace hod::inline gamesystems
{
	class ResourceRefBase;
}

namespace hod::inline editor
{
	class Asset;

	enum class Platform : uint32_t
	{
		Windows = (1 << 0),
		MacOs = (1 << 1),
		Linux = (1 << 2),
		Android = (1 << 3),
		Ios = (1 << 4),

		All = std::numeric_limits<std::underlying_type_t<Platform>>::max()
	};

	/// @brief What a resource is cooked for, named as the build config of the application it goes in (see CMake/BuildConfigs.cmake): Development
	/// keeps what helps to develop (a texture's name), Shipping is what is delivered to the players. It only affects what gets baked into a cooked
	/// Resource; the runtime ResourceManager never needs to pick between variants of it, unlike Language, so it lives here rather than in
	/// GameSystems/Resource/ResourceVariant.hpp.
	enum class Config : uint8_t
	{
		Development = (1 << 0),
		Shipping = (1 << 1),

		All = std::numeric_limits<std::underlying_type_t<Config>>::max()
	};

	HOD_EDITOR_API std::string_view ToString(Config config);
	/// @brief The name of one platform's folder (see GetCookedDirPath): the one CMake gives it (HOD_PLATFORM_NAME)
	HOD_EDITOR_API std::string_view ToString(Platform platform);

	// The platform the editor runs on: the one it cooks for to load the resources itself, see Project
	HOD_EDITOR_API Platform GetEditorPlatform();

	/// @brief Where the cookers write what they cook for one platform and one config (Project::GetResourceDirPath()/<platform>/<config>), each variant in
	/// its folder (ResourceVariant::UnlocalizedName, a language's name), each resource as <uid>.res: the editor's ResourceManager loads its platform's
	/// Development (see Project), an application build takes its platform's Shipping (see ApplicationBuild)
	HOD_EDITOR_API Path GetCookedDirPath(Platform platform, Config config);

	/// @brief
	class HOD_EDITOR_API Cooker
	{
	public:
		Cooker() = default;
		Cooker(const Cooker&) = delete;
		Cooker(Cooker&&) = delete;
		virtual ~Cooker() = default;

		Cooker& operator=(const Cooker&) = delete;
		Cooker& operator=(Cooker&&) = delete;

	public:
		bool Cook(const Path& path, uint32_t platforms, uint8_t configs, uint32_t languages, uint64_t taskId);
		bool Cook(const Asset& asset, uint32_t platforms, uint8_t configs, uint32_t languages, uint64_t taskId);

		uint32_t GetCookerVersion() const { return _cookerVersion; }

		/// @brief Those of its last cook (see AddDependency), as written in its resource
		const Vector<UID>& GetMandatoryDependencies() const { return _mandatoryDependencies; }
		const Vector<UID>& GetSoftDependencies() const { return _softDependencies; }

	protected:

		virtual bool FillDataBlock(const Asset& asset, uint32_t platforms, uint8_t configs, uint32_t languages) = 0;
		void UpdateFillDataBlockProgress(float percent);
		void UpdateFillDataBlockDescription(std::string_view description);

		Stream& AddDataBlockStream(std::string_view name, bool compressed, uint32_t platforms, uint8_t configs, uint32_t languages);

		/// @brief By FillDataBlock: a resource the one cooked needs at runtime, the UID of its asset, written in each of its variants (see
		/// ResourceContainer::GetMandatoryDependencies). Of the kind the runtime resource needs it, whatever the editor's data say (a material
		/// instance's material: mandatory, its resource is built with it). Once each (mandatory over soft), not an invalid UID nor its own asset's
		void AddDependency(const UID& uid, DependencyKind kind);
		/// @brief Each UID written in documentNode (see ResourceRefBase::CollectUids), of this kind
		void AddDependencies(const DocumentNode& documentNode, DependencyKind kind);
		/// @brief Each of these references (see ResourceRefBase::CollectReferences, ReferenceFilter::All), of its kind (IsMandatory)
		void AddDependencies(const Vector<const ResourceRefBase*>& references);

		void SetCookerVersion(uint32_t cookerVersion);

	private:
		void ClearDataBlocks();

	private:
		Path _tmpDir;
		uint64_t _taskId = 0;

		// Of the cook going on (see AddDependency)
		UID         _assetUid;
		Vector<UID> _mandatoryDependencies;
		Vector<UID> _softDependencies;

		uint32_t _cookerVersion = 0;

		class DataBlock
		{
		public:
			DataBlock(std::string_view name, const Path& tmpFile, bool compressed, uint32_t platforms, uint8_t configs, uint32_t languages)
			: _name(name)
			, _spillStream(SpillStream::DefaultThreshold, tmpFile)
			, _compressionStream(_spillStream)
			, _compressed(compressed)
			, _platforms(platforms)
			, _configs(configs)
			, _languages(languages)
			{
			}

			const String& GetName() const { return _name; }
			bool GetCompressed() const { return _compressed; }
			Stream& GetStream() { return _compressed ? static_cast<Stream&>(_compressionStream) : static_cast<Stream&>(_spillStream); }

			uint32_t GetPlatforms() const { return _platforms; }
			uint8_t GetConfigs() const { return _configs; }
			uint32_t GetLanguages() const { return _languages; }

		private:
			String _name;
			SpillStream _spillStream;
			CompressionStream _compressionStream;
			bool _compressed;

			uint32_t _platforms;
			uint8_t _configs;
			uint32_t _languages;
		};
		Vector<DataBlock*> _dataBlocks;
	};
}
