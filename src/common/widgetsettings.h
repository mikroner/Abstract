// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dolphinsettings.h"
#include <QString>

namespace Abstract {
// The existing Dolphin enum is the shared set of region identifiers; Dolphin
// retains its own settings file and app-specific regions.
inline constexpr std::array<DolphinSurface,7> widgetRegions{
    DolphinSurface::MenuBar,DolphinSurface::ToolBar,DolphinSurface::Tabs,
    DolphinSurface::Sidebar,DolphinSurface::StatusBar,DolphinSurface::SearchBar,
    DolphinSurface::Popup
};
enum class WidgetApplication { Unsupported, Dolphin, Konsole, Standard };
inline WidgetApplication widgetApplication(QString name)
{
    name=name.toLower();
    if(name.startsWith(QStringLiteral("org.kde.")))name.remove(0,8);
    if(name==QStringLiteral("dolphin"))return WidgetApplication::Dolphin;
    if(name==QStringLiteral("konsole"))return WidgetApplication::Konsole;
    // Do not enroll every process using the style: Qt Quick shells, settings
    // and custom renderers need separate integrations. Only standard chrome
    // is enabled for these opt-in, experimental Qt Widgets targets.
    if(name==QStringLiteral("kate") || name==QStringLiteral("kwrite")
       || name==QStringLiteral("ark") || name==QStringLiteral("okular")
       || name==QStringLiteral("gwenview") || name==QStringLiteral("kcalc"))
        return WidgetApplication::Standard;
    return WidgetApplication::Unsupported;
}
struct WidgetValues {
    DolphinValues global{};
    DolphinValues konsole{};
    bool overrideKonsole=false;
    bool operator==(const WidgetValues &) const = default;
    const DolphinValues &effective(WidgetApplication app) const
    {
        return app==WidgetApplication::Konsole && overrideKonsole?konsole:global;
    }
};
inline QString widgetConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/Abstract/widgets.ini";
}
inline WidgetValues widgetDefaults(ProfileMode mode)
{
    WidgetValues result;
    const auto defaults=dolphinDefaults(mode);
    for(auto region:widgetRegions)result.global[size_t(region)]=result.konsole[size_t(region)]=defaults[size_t(region)];
    return result;
}
inline WidgetValues readWidgetValues(ProfileMode mode=currentProfileMode())
{
    QSettings prefs(widgetConfigPath(),QSettings::IniFormat);
    auto result=widgetDefaults(mode);
    result.overrideKonsole=prefs.value(profilePrefix(mode)+"Konsole/Override",prefs.value("Konsole/Override",false)).toBool();
    for(auto region:widgetRegions) {
        const auto i=size_t(region);
        const auto key=QString::fromLatin1(dolphinKeys[i])+"/";
        result.global[i]=readSurface(prefs,"Global/"+key,mode,result.global[i]);
        result.konsole[i]=readSurface(prefs,"Konsole/"+key,mode,result.global[i]);
    }
    return result;
}
inline bool writeWidgetValues(const WidgetValues &values,ProfileMode mode=currentProfileMode())
{
    QSettings prefs(widgetConfigPath(),QSettings::IniFormat);
    prefs.setValue(profilePrefix(mode)+"Konsole/Override",values.overrideKonsole);
    for(auto region:widgetRegions) {
        const auto i=size_t(region);
        const auto key=QString::fromLatin1(dolphinKeys[i])+"/";
        writeSurface(prefs,"Global/"+key,mode,values.global[i]);
        writeSurface(prefs,"Konsole/"+key,mode,values.konsole[i]);
    }
    prefs.sync();
    return prefs.status()==QSettings::NoError;
}

inline bool ownsClientBlur(WidgetApplication app)
{
    // Konsole sets its own full-client blur as the active terminal profile
    // changes. The framework exposes no portable way to merge/query that
    // request. Retain the application's own blur rather than override it.
    return app==WidgetApplication::Dolphin || app==WidgetApplication::Standard;
}
}
