// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QWidget>

// System Settings uses its own native title class for legacy KCMs.
// Reproduce its meta-object role without linking to System Settings.
class CustomTitle final : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
