// SPDX-License-Identifier: GPL-3.0-or-later
#include "abstractstyle.h"
#include <QStylePlugin>
#include <QStyleFactory>

class AbstractStylePlugin final : public QStylePlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QStyleFactoryInterface" FILE "abstract.json")
public:
    QStyle *create(const QString &key) override {
        if (key.compare(QStringLiteral("Abstract"), Qt::CaseInsensitive) != 0)
            return nullptr;
        auto *base = QStyleFactory::create(QStringLiteral("Breeze"));
        return base ? new Abstract::Style(base) : nullptr;
    }
};
#include "plugin.moc"
