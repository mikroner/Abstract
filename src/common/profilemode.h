// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QRegularExpression>
#include <optional>

namespace Abstract {
enum class ProfileMode { Dark, Light };
inline QString profilePrefix(ProfileMode mode)
{
    return mode==ProfileMode::Dark ? QStringLiteral("Dark/") : QStringLiteral("Light/");
}
// A compatible scheme uses the file ID Abstract<Name>Dark or
// Abstract<Name>Light. The base AbstractDark/Light IDs are included.
// Limit the family to safe file IDs, not arbitrary paths or substrings.
inline std::optional<ProfileMode> abstractSchemeProfile(const QString &id)
{
    static const QRegularExpression pattern(QStringLiteral("^Abstract[A-Za-z0-9_-]*(Dark|Light)\\z"),
                                             QRegularExpression::CaseInsensitiveOption);
    if(!pattern.match(id).hasMatch())return std::nullopt;
    return id.endsWith("Light",Qt::CaseInsensitive)?ProfileMode::Light:ProfileMode::Dark;
}
inline QString selectedColorScheme()
{
    QSettings globals(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/kdeglobals",QSettings::IniFormat);
    // QSettings maps a literal KDE [General] section to top-level keys.
    // Also accept the escaped [%General] representation used by older
    // Abstract test/config writers.
    globals.sync();
    return globals.value("ColorScheme",globals.value("General/ColorScheme")).toString();
}
// Existing non-Abstract profile selection remains unchanged.
inline ProfileMode currentProfileMode()
{
    const auto id=selectedColorScheme();
    if(const auto mode=abstractSchemeProfile(id))return *mode;
    return id.contains("Light",Qt::CaseInsensitive)?ProfileMode::Light:ProfileMode::Dark;
}
// Defaults are identical in both profiles; persisted values stay independent.
inline constexpr int defaultOpacity=45;
inline constexpr int defaultPanelOpacity=25;
inline constexpr int defaultKWinBlurStrength=65;
}
