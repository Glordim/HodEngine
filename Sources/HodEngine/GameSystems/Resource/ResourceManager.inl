
namespace hod::inline gamesystems
{
	/// @brief
	/// @tparam _Resource_
	/// @param uid
	/// @return
	template<typename _Resource_>
	ResourceHandle<_Resource_> ResourceManager::GetResource(const UID& uid)
	{
		return ResourceHandle<_Resource_>::StaticCast(GetResource(_Resource_::GetReflectionDescriptor(), uid));
	}
}
