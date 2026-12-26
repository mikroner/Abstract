// SPDX-License-Identifier: GPL-3.0-or-later
#include "settingswidget.h"
#include <QObject>

// QPluginLoader locates the module; Plasma resolves the C factory via QLibrary.
class AbstractStyleConfigPlugin final : public QObject {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.kde.Abstract.StyleConfig")
};

extern "C" Q_DECL_EXPORT QWidget *allocate_kstyle_config(QWidget *parent)
{
    return new Abstract::SettingsWidget(parent);
}

#include "styleconfigplugin.moc"
