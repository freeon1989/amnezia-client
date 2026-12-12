#include "ruTrafficSettings.h"

namespace amnezia::ru_bypass
{

    RuTrafficMode RuTrafficSettings::read(const QSettings &settings)
    {
        if (!settings.contains(ruTrafficModeSettingsKey))
            return RuTrafficMode::Bypass;
        return modeFromStored(settings.value(ruTrafficModeSettingsKey));
    }

    void RuTrafficSettings::write(QSettings &settings, RuTrafficMode mode)
    {
        settings.setValue(ruTrafficModeSettingsKey, modeToStored(mode));
    }

}
