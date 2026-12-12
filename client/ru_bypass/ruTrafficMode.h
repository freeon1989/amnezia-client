#ifndef RUTRAFFICMODE_H
#define RUTRAFFICMODE_H

#include <QLatin1String>
#include <QVariant>

namespace amnezia::ru_bypass
{

    inline constexpr QLatin1String ruTrafficModeSettingsKey("Conf/ruTrafficMode");
    inline constexpr QLatin1String ruBypassCidrsKey("ruBypassCidrs");
    inline constexpr QLatin1String ruBlockCidrsKey("ruBlockCidrs");
    inline constexpr QLatin1String ruBlockOnlyKey("ruBlockOnly");

    enum class RuTrafficMode {
        Bypass = 0,
        StrictBlock = 1,
        Off = 2
    };

    inline RuTrafficMode modeFromStored(const QVariant &stored)
    {
        if (!stored.isValid())
            return RuTrafficMode::Bypass;

        bool ok = false;
        const int value = stored.toInt(&ok);
        if (!ok)
            return RuTrafficMode::Bypass;

        switch (value) {
        case static_cast<int>(RuTrafficMode::Bypass):
        case static_cast<int>(RuTrafficMode::StrictBlock):
        case static_cast<int>(RuTrafficMode::Off): return static_cast<RuTrafficMode>(value);
        default: return RuTrafficMode::Bypass;
        }
    }

    inline QVariant modeToStored(RuTrafficMode mode)
    {
        return static_cast<int>(mode);
    }

}

#endif
