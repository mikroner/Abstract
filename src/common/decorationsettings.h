// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "profilemode.h"
#include <algorithm>

namespace Abstract {
struct TitlebarValue {
    bool transparent=false;
    bool blur=false;
    int opacity=defaultOpacity;
    bool operator==(const TitlebarValue &) const = default;
};
inline TitlebarValue titlebarDefaults(ProfileMode)
{
    return {};
}
// prefs is at the Decoration group. Old configurations used a single
// transparency/blur flag; inherit it independently on both profiles until
// that profile is explicitly saved. Existing opacity keys remain unchanged.
inline QString titlebarKey(ProfileMode mode,const char *suffix)
{
    return (mode==ProfileMode::Dark?QStringLiteral("Dark"):QStringLiteral("Light"))+QString::fromLatin1(suffix);
}
inline TitlebarValue readTitlebarValue(QSettings &prefs,ProfileMode mode)
{
    const auto legacyBlur=prefs.value("Blur",false).toBool();
    const auto legacyTransparent=prefs.value("Transparent",legacyBlur).toBool();
    return {prefs.value(titlebarKey(mode,"Transparent"),legacyTransparent).toBool(),
        prefs.value(titlebarKey(mode,"Blur"),legacyBlur).toBool(),
        std::clamp(prefs.value(titlebarKey(mode,"Opacity"),titlebarDefaults(mode).opacity).toInt(),45,100)};
}
inline void writeTitlebarValue(QSettings &prefs,ProfileMode mode,const TitlebarValue &value)
{
    prefs.setValue(titlebarKey(mode,"Transparent"),value.transparent);
    prefs.setValue(titlebarKey(mode,"Blur"),value.blur);
    prefs.setValue(titlebarKey(mode,"Opacity"),std::clamp(value.opacity,45,100));
}
}
