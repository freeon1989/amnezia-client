#ifndef RUTRAFFICSETTINGS_H
#define RUTRAFFICSETTINGS_H

#include <QSettings>

#include "ruTrafficMode.h"

namespace amnezia::ru_bypass
{

    class RuTrafficSettings
    {
    public:
        static RuTrafficMode read(const QSettings &settings);
        static void write(QSettings &settings, RuTrafficMode mode);
    };

}

#endif
