#pragma once
#include "HodEngine/Game/Export.hpp"
#include <memory>
#include <unordered_map>

#include <HodEngine/Core/Assert.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>

#include "HodEngine/Game/Component.hpp"

namespace hod::inline game
{
    class HOD_GAME_API WeakComponentBase
    {
        REFLECTED_CLASS_NO_VIRTUAL(WeakComponentBase)

        //DESCRIBE_REFLECTED_CLASS_NO_PARENT(WeakComponent)

    public:

        public:

                            WeakComponentBase(ReflectionDescriptor* componentDescriptor);
                            WeakComponentBase(ReflectionDescriptor* componentDescriptor, Component* pointer);
        virtual             ~WeakComponentBase();

        WeakComponentBase&   operator = (const WeakComponentBase& copy);
        WeakComponentBase&   operator = (Component* pointer);

        bool                 operator==(const WeakComponentBase& other) const;

    public:

        /// @return Its component, nullptr once destroyed (nothing kept alive)
        Component*                  Get() const;

        ReflectionDescriptor*       GetComponentDescriptor() const;

        void                        SetPointer(Component* pointer);

    private:

        ReflectionDescriptor*           _componentDescriptor = nullptr;

        mutable WeakPtr<Component>      _pointer;
    };

    /// @brief A reference to a component of another entity, set in the editor (a property) or by the game. Weak: it keeps nothing alive, null
    /// once the component is destroyed. Expected to be there: _circle->Jump() (asserted). Optional, or destroyed meanwhile: if (_circle),
    /// or Get(). A component of its own entity is a RequiredComponent
    /// @tparam _Component_
    template<typename _Component_>
    class WeakComponent : public WeakComponentBase
    {
    public:

        WeakComponent()
        : WeakComponentBase(&_Component_::GetReflectionDescriptor())
        {
        }

        /// @brief 
        /// @param pointer 
        WeakComponent(_Component_* pointer)
        : WeakComponentBase(&_Component_::GetReflectionDescriptor(), pointer)
        {
        }

        /// @brief 
        ~WeakComponent()
        {
        }

        /// @brief 
        /// @return 
        _Component_* Get() const
        {
            return static_cast<_Component_*>(WeakComponentBase::Get());
        }

        /// @brief Its component, that must be there (asserted)
        _Component_* operator->() const
        {
            _Component_* component = Get();
            Assert(component != nullptr && "WeakComponent null: not set, or its component destroyed");
            return component;
        }

        /// @return false when not set, or once its component is destroyed
        explicit operator bool() const
        {
            return WeakComponentBase::Get() != nullptr;
        }
    };
}
