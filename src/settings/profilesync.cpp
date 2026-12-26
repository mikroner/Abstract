// SPDX-License-Identifier: GPL-3.0-or-later
// Session-only, event-driven integration. No polling and no application patches.
#include "../common/profilemode.h"
#include <QCoreApplication>
#include <QDBusInterface>
#include <QDBusPendingCall>
#include <QDBusReply>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLockFile>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>

namespace {
QString configRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
}
bool writeStrength(const QVariant &value)
{
    QStringList args{"--file","kwinrc","--group","Effect-blur","--key","BlurStrength"};
    if(value.isValid())args<<value.toString();else args<<"--delete";
    QProcess writer;
    writer.start("kwriteconfig6",args);
    if(!writer.waitForFinished(3000) || writer.exitStatus()!=QProcess::NormalExit || writer.exitCode()!=0) {
        qWarning()<<"Abstract: could not set KWin blur strength";
        return false;
    }
    QDBusInterface effects("org.kde.KWin","/Effects","org.kde.kwin.Effects");
    effects.asyncCall("reconfigureEffect",QStringLiteral("blur"));
    return true;
}
void synchronize()
{
    const auto root=configRoot();
    QSettings globals(root+"/kdeglobals",QSettings::IniFormat);
    QSettings profiles(root+"/Abstract/transparency.ini",QSettings::IniFormat);
    QSettings runtime(root+"/Abstract/profile-runtime.ini",QSettings::IniFormat);
    QSettings kwin(root+"/kwinrc",QSettings::IniFormat);
    const auto scheme=globals.value("General/ColorScheme").toString();
    const bool dark=scheme=="AbstractDark", light=scheme=="AbstractLight";
    const auto old=kwin.value("Effect-blur/BlurStrength");
    if(!dark && !light) {
        // Only restore our own last value; don't undo manual changes in KWin.
        if(runtime.contains("LastApplied")) {
            if(old.toInt()==runtime.value("LastApplied").toInt() &&
               !writeStrength(runtime.value("Previous")))return;
            runtime.clear();runtime.sync();
        }
        return;
    }
    const auto mode=dark?QStringLiteral("Dark/"):QStringLiteral("Light/");
    const int percent=std::clamp(profiles.value(mode+"BlurStrength",Abstract::defaultKWinBlurStrength).toInt(),0,100);
    // KWin's built-in blur effect has 15 discrete strength steps. Zero
    // represents the weakest step; the existing per-region blur switches
    // determine whether blur is requested at all.
    const int step=1+qRound(14*percent/100.);
    const auto signature=scheme+":"+QString::number(percent);
    if(runtime.value("Signature").toString()==signature)return;
    if(!runtime.contains("LastApplied")) {
        if(old.isValid())runtime.setValue("Previous",old);
        else runtime.remove("Previous");
    }
    if(old.toInt()!=step && !writeStrength(step))return;
    runtime.setValue("LastApplied",step);
    runtime.setValue("Signature",signature);
    runtime.sync();
}
bool applyPlasmaTheme(const QString &id)
{
    QProcess process;
    process.start("plasma-apply-desktoptheme",{id});
    if(!process.waitForFinished(7000)) {
        process.kill();process.waitForFinished(1000);
        qWarning()<<"Abstract: Plasma theme reactivation timed out";
        return false;
    }
    return process.exitStatus()==QProcess::NormalExit && process.exitCode()==0;
}
void refreshThemes()
{
    QProcess refresh;
    refresh.start(QStringLiteral(ABSTRACT_HELPER),{"refresh-managed","--source-root",QStringLiteral(ABSTRACT_THEME_ROOT)});
    if(!refresh.waitForFinished(15000) || refresh.exitStatus()!=QProcess::NormalExit || refresh.exitCode()!=0) {
        qWarning()<<"Abstract: Plasma theme refresh failed"<<refresh.readAllStandardError();
        return;
    }
    const auto updated=QString::fromUtf8(refresh.readAllStandardOutput()).split('\n',Qt::SkipEmptyParts);
    QSettings config(configRoot()+"/plasmarc",QSettings::IniFormat);
    const auto selected=config.value("Theme/name").toString();
    if(updated.contains(selected) && selected.endsWith("-Custom")) {
        // Force a real theme-change notification so the stale SVG cache is
        // discarded. Do this only for the managed theme already selected.
        const auto base=selected.chopped(7);
        if(applyPlasmaTheme(base) && !applyPlasmaTheme(selected))
            qWarning()<<"Abstract: select the refreshed custom Plasma style in System Settings:"<<selected;
    }
}
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    app.setApplicationName("abstract-profile-sync");
    if(!qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains("KDE",Qt::CaseInsensitive))return 0;
    const auto root=configRoot();
    QDir().mkpath(root+"/Abstract");
    QLockFile lock(root+"/Abstract/profile-sync.lock");
    if(!lock.tryLock(0))return 0;
    refreshThemes();
    synchronize();
    QFileSystemWatcher watcher;
    QTimer debounce;
    debounce.setSingleShot(true);
    debounce.setInterval(350);
    const auto watch=[&] {
        for(const auto &path:{root,root+"/Abstract",root+"/kdeglobals",root+"/Abstract/transparency.ini"}) {
            if(QFileInfo::exists(path) && !watcher.files().contains(path) && !watcher.directories().contains(path))
                watcher.addPath(path);
        }
    };
    QObject::connect(&watcher,&QFileSystemWatcher::fileChanged,&debounce,[&]{debounce.start();});
    QObject::connect(&watcher,&QFileSystemWatcher::directoryChanged,&debounce,[&]{debounce.start();});
    QObject::connect(&debounce,&QTimer::timeout,&app,[&]{watch();synchronize();});
    watch();
    return app.exec();
}
