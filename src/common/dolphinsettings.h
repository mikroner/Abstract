// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "profilemode.h"
#include <QSettings>
#include <QStandardPaths>
#include <array>
#include <algorithm>

namespace Abstract {
enum class DolphinSurface { MenuBar, ToolBar, AddressBar, Tabs, Sidebar, Files, StatusBar, SearchBar, FilterBar, SelectionBar, Popup, AlternatingRows, Count, None };
constexpr size_t DolphinSurfaceCount = size_t(DolphinSurface::Count);
inline constexpr std::array<const char *, DolphinSurfaceCount> dolphinKeys{
    "MenuBar", "ToolBar", "AddressBar", "Tabs", "Sidebar", "Files", "StatusBar", "SearchBar", "FilterBar", "SelectionBar", "Popup", "AlternatingRows"
};
struct DolphinSurfaceValue {
    bool enabled = false;
    bool blur = true;
    int opacity = defaultOpacity;
    bool operator==(const DolphinSurfaceValue &) const = default;
    bool translucent() const { return enabled && opacity < 100; }
};
using DolphinValues = std::array<DolphinSurfaceValue, DolphinSurfaceCount>;
inline QString dolphinConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/Abstract/dolphin.ini";
}
inline DolphinValues dolphinDefaults(ProfileMode)
{
    return {};
}
inline DolphinSurfaceValue readSurface(QSettings &prefs,const QString &group,ProfileMode mode,DolphinSurfaceValue fallback,int minimum=30)
{
    const auto get=[&](const QString &key,const QVariant &value) {
        // Read old unscoped values only for missing profile entries. Saving
        // either profile never changes the legacy data or the other profile.
        return prefs.value(profilePrefix(mode)+group+key,prefs.value(group+key,value));
    };
    return {get("Transparent",fallback.enabled).toBool(),get("Blur",fallback.blur).toBool(),
            std::clamp(get("Opacity",fallback.opacity).toInt(),minimum,100)};
}
inline void writeSurface(QSettings &prefs,const QString &group,ProfileMode mode,const DolphinSurfaceValue &value,int minimum=30)
{
    const auto key=profilePrefix(mode)+group;
    prefs.setValue(key+"Transparent",value.enabled);
    prefs.setValue(key+"Blur",value.blur);
    prefs.setValue(key+"Opacity",std::clamp(value.opacity,minimum,100));
}
inline DolphinValues readDolphinValues(ProfileMode mode=currentProfileMode())
{
    QSettings prefs(dolphinConfigPath(), QSettings::IniFormat);
    auto values=dolphinDefaults(mode);
    for(size_t i=0;i<values.size();++i) {
        const auto group=QString::fromLatin1(dolphinKeys[i])+"/";
        const bool extra=i>=size_t(DolphinSurface::SearchBar) && i<=size_t(DolphinSurface::SelectionBar);
        const auto files=QStringLiteral("Files/");
        const auto fallback=extra && (prefs.contains(files+"Opacity") || prefs.contains(profilePrefix(mode)+files+"Opacity"))
            ? values[size_t(DolphinSurface::Files)] : values[i];
        values[i]=readSurface(prefs,group,mode,fallback);
    }
    return values;
}
inline bool writeDolphinValues(const DolphinValues &values,ProfileMode mode=currentProfileMode())
{
    QSettings prefs(dolphinConfigPath(), QSettings::IniFormat);
    for(size_t i=0;i<values.size();++i)
        writeSurface(prefs,QString::fromLatin1(dolphinKeys[i])+"/",mode,values[i]);
    prefs.sync();
    return prefs.status()==QSettings::NoError;
}
}
