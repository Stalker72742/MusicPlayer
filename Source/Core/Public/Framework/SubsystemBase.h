//
// Created by Stalker7274 on 08.09.2025.
//

#ifndef MUSICPLAYER_SUBSYSTEMBASE_H
#define MUSICPLAYER_SUBSYSTEMBASE_H

#include <QDebug>
#include <QObject>

#include "SoundLinkApi.h"

/// @brief Non-template base of every subsystem: hooks Deinitialize() to application shutdown.
class SOUNDLINK_API SubsystemBase : public QObject
{
    Q_OBJECT

protected:
    /// @brief Connects Deinitialize() to QCoreApplication::aboutToQuit. Requires a QCoreApplication.
    SubsystemBase();

    /// @brief Called on QCoreApplication::aboutToQuit.
    ///
    /// Release anything that must not outlive the application here (network, processes, pending saves):
    /// the subsystem itself is destroyed only at static destruction, after QApplication.
    virtual void Deinitialize() {}
};

/// @brief Singleton subsystem (CRTP, Meyers singleton), created on the first Get().
///
/// Usage:
/// @code
/// class MySubsystem : public Subsystem<MySubsystem>
/// {
///     Q_OBJECT
///     friend class Subsystem<MySubsystem>;
///     MySubsystem();
/// };
///
/// MySubsystem::Get().DoSomething();
/// @endcode
/// A subsystem of the app that plugins may use is marked with SOUNDLINK_API and has SOUNDLINK_DECLARE_SUBSYSTEM after
/// the class and SOUNDLINK_DEFINE_SUBSYSTEM in its .cpp. A plugin can have subsystems of its own without any of it.
/// @tparam T The subsystem class itself.
template <typename T>
class Subsystem : public SubsystemBase
{
public:
    /// @brief The single instance, created on first use (only after QApplication).
    static T& Get()
    {
        static T instance;
        return instance;
    }

protected:
    Subsystem() = default;
};

/// @brief Keeps the instance of a subsystem in the app: otherwise every plugin would get one of its own, as Get() is
/// compiled into whatever calls it.
#define SOUNDLINK_DECLARE_SUBSYSTEM(Type) \
    template <>                           \
    SOUNDLINK_API Type& Subsystem<Type>::Get();

/// @brief The body of the Get() declared by SOUNDLINK_DECLARE_SUBSYSTEM.
#define SOUNDLINK_DEFINE_SUBSYSTEM(Type) \
    template <>                          \
    Type& Subsystem<Type>::Get()         \
    {                                    \
        static Type instance;            \
        return instance;                 \
    }

#endif // MUSICPLAYER_SUBSYSTEMBASE_H
