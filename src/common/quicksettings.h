// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dolphinsettings.h"
#include <QString>

namespace Abstract {
enum class QuickRegion { Window, Page, Toolbar, Navigation, Cards, Inputs, Rows, Count };
enum class QuickApplication { Discover, SystemMonitor, OtherKirigami, SystemSettings, Count, Unsupported };
inline constexpr size_t quickRegionCount=size_t(QuickRegion::Count);
inline constexpr size_t quickAppCount=size_t(QuickApplication::Count);
inline constexpr std::array<const char *,quickRegionCount> quickKeys{"Window","Page","Toolbar","Navigation","Cards","Inputs","Rows"};
inline constexpr std::array<const char *,quickAppCount> quickAppKeys{"Discover","SystemMonitor","OtherKirigami","SystemSettings"};
using QuickProfile=std::array<DolphinSurfaceValue,quickRegionCount>;
using QuickValues=std::array<QuickProfile,quickAppCount>;

inline QuickApplication quickApplication(QString name)
{
    name=name.toLower();
    if(name.startsWith(QStringLiteral("org.kde.")))name.remove(0,8);
    if(name==QStringLiteral("plasma-discover") || name==QStringLiteral("discover"))return QuickApplication::Discover;
    if(name==QStringLiteral("plasma-systemmonitor") || name==QStringLiteral("systemmonitor"))return QuickApplication::SystemMonitor;
    if(name=="systemsettings")return QuickApplication::SystemSettings;
    // A shared opt-in profile for known standalone Kirigami apps. Never
    // request alpha for plasmashell, arbitrary Qt Quick apps or unknown embedded KCM hosts.
    if(name=="elisa" || name=="kasts" || name=="neochat" || name=="tokodon"
       || name=="haruna" || name=="arianna" || name=="kdeconnect.app"
       || name=="kdeconnect-app")return QuickApplication::OtherKirigami;
    return QuickApplication::Unsupported;
}
inline QString quickConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/Abstract/kirigami.ini";
}
inline bool quickEnabled(const QuickProfile &profile)
{
    return std::any_of(profile.begin(),profile.end(),[](const auto &v){return v.translucent();});
}
inline QuickValues quickDefaults(ProfileMode)
{
    return {};
}
inline QuickValues readQuickValues(ProfileMode mode=currentProfileMode())
{
    QSettings prefs(quickConfigPath(),QSettings::IniFormat);
    auto result=quickDefaults(mode);
    for(size_t app=0;app<quickAppCount;++app)for(size_t row=0;row<quickRegionCount;++row) {
        const auto group=QString::fromLatin1(quickAppKeys[app])+"/"+QString::fromLatin1(quickKeys[row])+"/";
        auto fallback=result[app][row];
        // New controls inherit the corresponding older structural opt-in;
        // never enable glass in an application that was fully opaque.
        if(row>=size_t(QuickRegion::Cards)) {
            const auto &page=result[app][size_t(QuickRegion::Page)];
            const auto &toolbar=result[app][size_t(QuickRegion::Toolbar)];
            fallback.enabled=page.enabled || (row==size_t(QuickRegion::Inputs) && toolbar.enabled);
        }
        result[app][row]=readSurface(prefs,group,mode,fallback,0);
    }
    return result;
}
inline bool writeQuickValues(const QuickValues &values,ProfileMode mode=currentProfileMode())
{
    QSettings prefs(quickConfigPath(),QSettings::IniFormat);
    for(size_t app=0;app<quickAppCount;++app)for(size_t row=0;row<quickRegionCount;++row) {
        const auto group=QString::fromLatin1(quickAppKeys[app])+"/"+QString::fromLatin1(quickKeys[row])+"/";
        writeSurface(prefs,group,mode,values[app][row],0);
    }
    prefs.sync();
    return prefs.status()==QSettings::NoError;
}
}
