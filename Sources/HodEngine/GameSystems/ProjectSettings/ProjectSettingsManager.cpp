#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Document/DocumentReaderJson.hpp"
#include "HodEngine/Core/Document/DocumentWriterJson.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Reflection/Properties/ReflectionPropertyObject.hpp"
#include "HodEngine/Core/Reflection/ReflectionDescriptor.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitLocal.hpp"
#include "HodEngine/Core/Serialization/Serializer.hpp"

namespace hod::inline gamesystems
{
	namespace
	{
		/// @return The object a property is, nullptr for anything else
		const ReflectionDescriptor* GetObjectDescriptor(const ReflectionProperty& property)
		{
			if (property.GetRttiType() != ReflectionPropertyObject::GetRttiTypeStatic())
			{
				return nullptr;
			}
			return static_cast<const ReflectionPropertyObject&>(property).GetReflectionDescriptor();
		}

		/// @return true if one of its properties, its parents' or those of its objects, is local
		bool HasLocalProperties(const ReflectionDescriptor& descriptor)
		{
			for (const ReflectionDescriptor* level = &descriptor; level != nullptr; level = level->GetParent())
			{
				for (const ReflectionProperty* property : level->GetProperties())
				{
					const ReflectionDescriptor* object = GetObjectDescriptor(*property);
					if (property->FindTrait<ReflectionTraitLocal>() != nullptr || (object != nullptr && HasLocalProperties(*object)))
					{
						return true;
					}
				}
			}
			return false;
		}

		/// @brief Copies what one of the two files of a settings class holds
		/// @param source Its properties, written by the Serializer or read from a file
		/// @param local The local options, or all but them
		/// @param skipped The names of what source has and destination doesn't get, nullptr if they don't matter
		void CopyProperties(const ReflectionDescriptor& descriptor, const DocumentNode& source, bool local, DocumentNode& destination, Vector<String>* skipped = nullptr)
		{
			for (const DocumentNode* node = source.GetFirstChild(); node != nullptr; node = node->GetNextSibling())
			{
				const ReflectionProperty* property = descriptor.FindProperty(node->GetName());
				const bool                isLocal = property != nullptr && property->FindTrait<ReflectionTraitLocal>() != nullptr;
				if (isLocal == false && property != nullptr)
				{
					const ReflectionDescriptor* object = GetObjectDescriptor(*property);
					if (object != nullptr && HasLocalProperties(*object))
					{
						DocumentNode& objectNode = destination.AddChild(node->GetName());
						objectNode.SetType(DocumentNode::Type::Object);
						CopyProperties(*object, *node, local, objectNode, skipped);
						continue;
					}
				}
				if (isLocal == local)
				{
					destination.AddChild(node->GetName()).Copy(*node);
				}
				else if (skipped != nullptr)
				{
					skipped->PushBack(node->GetName());
				}
			}
		}

		/// @brief What one of the two files of settings is to hold
		bool MakeDocument(const ProjectSettings& settings, bool local, Document& document)
		{
			const ReflectionDescriptor& descriptor = settings.GetReflectionDescriptorV();
			Document                    all;
			if (Serializer::Serialize(descriptor, static_cast<const void*>(&settings), all.GetRootNode()) == false)
			{
				return false;
			}
			CopyProperties(descriptor, all.GetRootNode(), local, document.GetRootNode());
			return true;
		}

		/// @return true if path doesn't say what document does: it holds something else, or doesn't exist while settings aren't the default ones
		bool IsOutdated(const Path& path, const ProjectSettings& settings, bool local, Document& document)
		{
			Document current;
			if (FileSystem::GetInstance()->Exists(path))
			{
				DocumentReaderJson reader;
				if (reader.Read(current, path) == false)
				{
					return true;
				}
			}
			else
			{
				const ReflectionDescriptor& descriptor = settings.GetReflectionDescriptorV();
				ProjectSettings*            defaultSettings = static_cast<ProjectSettings*>(descriptor.CreateInstance());
				const bool                  made = MakeDocument(*defaultSettings, local, current);
				descriptor.DeleteInstance(defaultSettings);
				if (made == false)
				{
					return true;
				}
			}

			DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
			String             currentText;
			String             text;
			return writer.WriteText(current, currentText) == false || writer.WriteText(document, text) == false || currentText != text;
		}
	}

	_SingletonConstructor(ProjectSettingsManager) {}

	ProjectSettingsManager::~ProjectSettingsManager()
	{
		for (ProjectSettings* settings : _settings)
		{
			settings->GetReflectionDescriptorV().DeleteInstance(settings);
		}
	}

	/// @brief Creates the instance of the class descriptor describes (with its default values, overwritten by its file if already loaded)
	/// @return the instance, the existing one if already registered
	ProjectSettings* ProjectSettingsManager::Register(const ReflectionDescriptor& descriptor)
	{
		ProjectSettings* settings = Get(descriptor);
		if (settings != nullptr)
		{
			return settings;
		}

		settings = static_cast<ProjectSettings*>(descriptor.CreateInstance());
		_settings.PushBack(settings);

		if (_directory.Empty() == false)
		{
			LoadSettings(*settings);
		}
		return settings;
	}

	/// @brief
	/// @param descriptor
	void ProjectSettingsManager::Unregister(const ReflectionDescriptor& descriptor)
	{
		for (uint32_t index = 0; index < _settings.Size(); ++index)
		{
			if (_settings[index]->GetReflectionDescriptorV().GetType() == descriptor.GetType())
			{
				descriptor.DeleteInstance(_settings[index]);
				_settings.Erase(index);
				return;
			}
		}
	}

	/// @brief
	/// @param descriptor
	/// @return
	ProjectSettings* ProjectSettingsManager::Get(const ReflectionDescriptor& descriptor) const
	{
		for (ProjectSettings* settings : _settings)
		{
			if (settings->GetReflectionDescriptorV().GetType() == descriptor.GetType())
			{
				return settings;
			}
		}
		return nullptr;
	}

	/// @brief
	/// @return
	const Vector<ProjectSettings*>& ProjectSettingsManager::GetAll() const
	{
		return _settings;
	}

	/// @brief
	/// @param directory
	/// @return false if a settings file couldn't be read (the others are loaded anyway)
	bool ProjectSettingsManager::Load(const Path& directory)
	{
		_directory = directory;

		bool result = true;
		for (ProjectSettings* settings : _settings)
		{
			result &= LoadSettings(*settings);
		}
		return result;
	}

	/// @brief
	/// @param settings
	/// @return
	bool ProjectSettingsManager::Save(const ProjectSettings& settings) const
	{
		if (_directory.Empty())
		{
			OUTPUT_ERROR("ProjectSettingsManager::Save: no directory loaded");
			return false;
		}
		return Save(_directory, settings);
	}

	/// @brief
	/// @param directory
	/// @param settings
	/// @return
	bool ProjectSettingsManager::Save(const Path& directory, const ProjectSettings& settings)
	{
		if (FileSystem::GetInstance()->Exists(directory) == false && FileSystem::GetInstance()->CreateDirectories(directory) == false)
		{
			OUTPUT_ERROR("ProjectSettingsManager::Save: can't create {}", directory);
			return false;
		}

		const ReflectionDescriptor& descriptor = settings.GetReflectionDescriptorV();
		for (bool local : {false, true})
		{
			const Path path = local ? GetLocalFilePath(directory, descriptor) : GetFilePath(directory, descriptor);
			Document   document;
			if (MakeDocument(settings, local, document) == false)
			{
				return false;
			}
			if (IsOutdated(path, settings, local, document) == false)
			{
				continue;
			}
			DocumentWriterJson writer;
			if (writer.Write(document, path) == false)
			{
				OUTPUT_ERROR("ProjectSettingsManager::Save: can't write {}", path);
				return false;
			}
		}
		return true;
	}

	/// @brief
	/// @param settings
	/// @return
	bool ProjectSettingsManager::IsProjectFileOutdated(const ProjectSettings& settings) const
	{
		Document document;
		return MakeDocument(settings, false, document) == false ||
		       IsOutdated(GetFilePath(_directory, settings.GetReflectionDescriptorV()), settings, false, document);
	}

	/// @brief
	/// @return
	const Path& ProjectSettingsManager::GetDirectory() const
	{
		return _directory;
	}

	/// @brief
	/// @param directory
	/// @param descriptor
	/// @return
	Path ProjectSettingsManager::GetFilePath(const Path& directory, const ReflectionDescriptor& descriptor)
	{
		return directory / (descriptor.GetTypeName() + ".json");
	}

	/// @brief
	/// @param directory
	/// @param descriptor
	/// @return
	Path ProjectSettingsManager::GetLocalFilePath(const Path& directory, const ReflectionDescriptor& descriptor)
	{
		return directory / (descriptor.GetTypeName() + LocalFileSuffix);
	}

	/// @brief
	/// @param path
	/// @return
	bool ProjectSettingsManager::IsLocalFile(const Path& path)
	{
		return path.GetString().EndsWith(LocalFileSuffix);
	}

	/// @brief
	/// @param settings
	/// @return true if loaded or without file (the local options are read even if the project's file can't be)
	bool ProjectSettingsManager::LoadSettings(ProjectSettings& settings) const
	{
		const ReflectionDescriptor& descriptor = settings.GetReflectionDescriptorV();

		bool result = true;
		for (bool local : {false, true}) // The local options over the project's
		{
			const Path path = local ? GetLocalFilePath(_directory, descriptor) : GetFilePath(_directory, descriptor);
			if (FileSystem::GetInstance()->Exists(path) == false)
			{
				continue;
			}

			Document           document;
			DocumentReaderJson reader;
			if (reader.Read(document, path) == false)
			{
				OUTPUT_ERROR("ProjectSettingsManager: can't read {}", path);
				result = false;
				continue;
			}

			if (local == false)
			{
				result &= Serializer::Deserialize(descriptor, static_cast<void*>(&settings), document.GetRootNode());
				continue;
			}

			Document       options;
			Vector<String> skipped;
			CopyProperties(descriptor, document.GetRootNode(), true, options.GetRootNode(), &skipped);
			for (const String& name : skipped)
			{
				OUTPUT_WARNING("ProjectSettingsManager: {} ignored in {}: not a local option, the project's file says it", name, path);
			}
			result &= Serializer::Deserialize(descriptor, static_cast<void*>(&settings), options.GetRootNode());
		}
		return result;
	}
}
