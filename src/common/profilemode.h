// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QSettings>
#include <QStandardPaths>
#include <QString>

namespace Abstract {
enum class ProfileMode { Dark, Light };
inline QString profilePrefix(ProfileMode mode)
{
    return mode==ProfileMode::Dark ? QStringLiteral("Dark/") : QStringLiteral("Light/");
}
// The selected KDE scheme is available even before the first window/palette
// has been initialized. Existing clients select their profile on startup.
inline ProfileMode currentProfileMode()
{
    QSettings globals(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/kdeglobals",QSettings::IniFormat);
    return globals.value("General/ColorScheme").toString().contains("Light",Qt::CaseInsensitive)
        ? ProfileMode::Light : ProfileMode::Dark;
}
// Defaults are identical in both profiles; persisted values stay independent.
inline constexpr int defaultOpacity=45;
inline constexpr int defaultPanelOpacity=25;
inline constexpr int defaultKWinBlurStrength=65;
}
