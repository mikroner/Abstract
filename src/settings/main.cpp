// SPDX-License-Identifier: GPL-3.0-or-later
#include "settingswidget.h"
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QVBoxLayout>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("Abstract Settings");
    app.setOrganizationName("Abstract");
    QDialog window;
    window.setWindowTitle(QObject::tr("Abstract Settings"));
    window.resize(700, 590);
    auto *layout = new QVBoxLayout(&window);
    auto *settings = new Abstract::SettingsWidget(&window);
    layout->addWidget(settings);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel
                                      | QDialogButtonBox::Apply | QDialogButtonBox::RestoreDefaults);
    layout->addWidget(buttons);
    // Enter within a numeric setting commits text instead of accepting and
    // closing the entire dialog. Applying still requires an explicit action.
    for(auto *button:buttons->findChildren<QPushButton *>()) {
        button->setAutoDefault(false);
        button->setDefault(false);
    }
    auto *apply = buttons->button(QDialogButtonBox::Apply);
    apply->setEnabled(settings->isDirty());
    QObject::connect(settings, &Abstract::SettingsWidget::changed, apply, &QPushButton::setEnabled);
    QObject::connect(apply, &QPushButton::clicked, settings, &Abstract::SettingsWidget::saveSettings);
    QObject::connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked,
                     settings, &Abstract::SettingsWidget::defaults);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &window, [&] {
        if (!settings->isDirty() || settings->saveSettings()) window.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &window, &QDialog::reject);
    window.exec();
    return 0;
}
