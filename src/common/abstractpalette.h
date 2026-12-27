// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "profilemode.h"
#include <KConfig>
#include <KConfigGroup>
#include <QPalette>
#include <QColor>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QDir>
#include <algorithm>
#include <array>
#include <QStringList>
#include <optional>

namespace Abstract::Palette {
// A scheme describes actual colors, independently of its opacity profile.
// No new native code is required to add an Abstract<Name>Dark/Light scheme.
struct Scheme {
    ProfileMode mode;
    QColor window, base, button;
    QColor activeHeader, activeText;
    QColor inactiveWindow, inactiveBase, inactiveAlternate, inactiveHeader, inactiveHighlight, inactiveText;
    bool matches(const QPalette &p) const {
        return p.color(QPalette::Active,QPalette::Base)==base &&
            (p.color(QPalette::Active,QPalette::Window)==window || p.color(QPalette::Active,QPalette::Button)==button);
    }
    QColor header(bool active) const {return active?activeHeader:inactiveHeader;}
    QColor text(bool active) const {return active?activeText:inactiveText;}
};
inline QColor shifted(QColor c,ProfileMode mode)
{
    const int delta=mode==ProfileMode::Dark?32:-12;
    const auto shift=[&](int v){return std::clamp(v+delta,0,255);};
    return QColor(shift(c.red()),shift(c.green()),shift(c.blue()));
}
// Read literal KDE RGB/RGBA entries through KConfigCore's QString API.
// The QVariant/QColor conversion relies on ConfigGui's startup registration;
// an --as-needed link can discard that library in standalone/Quick hosts.
// Do not require GUI conversion hooks or accept malformed channel values.
inline QColor parseColor(const QString &value,QColor fallback=QColor())
{
    const auto parts=value.trimmed().split(QLatin1Char(','));
    if(parts.size()==1) {
        const auto color=QColor::fromString(parts.constFirst().trimmed());
        return color.isValid()?color:fallback;
    }
    if(parts.size()!=3 && parts.size()!=4)return fallback;
    std::array<int,4> channels{0,0,0,255};
    for(qsizetype i=0;i<parts.size();++i) {
        bool ok=false;
        const int channel=parts.at(i).trimmed().toInt(&ok,10);
        if(!ok || channel<0 || channel>255)return fallback;
        channels[size_t(i)]=channel;
    }
    return QColor(channels[0],channels[1],channels[2],channels[3]);
}
inline QColor readColor(const KConfigGroup &group,const char *key,QColor fallback=QColor())
{
    return parseColor(group.readEntry(key,QString()),fallback);
}
inline std::optional<Scheme> readScheme(const QString &path,ProfileMode mode)
{
    KConfig config(path,KConfig::SimpleConfig);
    const auto read=[&](const char *name,const char *key,bool inactive=false,QColor fallback=QColor()) {
        auto group=config.group(name);
        if(inactive)group=group.group("Inactive");
        return readColor(group,key,fallback);
    };
    const auto window=read("Colors:Window","BackgroundNormal");
    const auto base=read("Colors:View","BackgroundNormal");
    const auto button=read("Colors:Button","BackgroundNormal");
    const auto alternate=read("Colors:View","BackgroundAlternate",false,base);
    const auto selection=read("Colors:Selection","BackgroundNormal");
    const auto ink=read("Colors:Window","ForegroundNormal");
    if(!window.isValid() || !base.isValid() || !button.isValid() || !ink.isValid() || !selection.isValid())
        return std::nullopt;
    const auto header=read("Colors:Header","BackgroundNormal",false,button);
    const auto headerText=read("Colors:Header","ForegroundNormal",false,ink);
    const auto wm=config.group("WM");
    const auto inactiveHeader=read("Colors:Header","BackgroundNormal",true,
                                  readColor(wm,"inactiveBackground",shifted(header,mode)));
    const auto inactiveText=read("Colors:Header","ForegroundNormal",true,
                                readColor(wm,"inactiveForeground",QColor(mode==ProfileMode::Dark?"#b8b8b8":"#a0a0a0")));
    return Scheme{mode,window,base,button,header,headerText,
        read("Colors:Window","BackgroundNormal",true,shifted(window,mode)),
        read("Colors:View","BackgroundNormal",true,shifted(base,mode)),
        read("Colors:View","BackgroundAlternate",true,shifted(alternate,mode)),
        inactiveHeader,read("Colors:Selection","BackgroundNormal",true,shifted(selection,mode)),inactiveText};
}

// Keep the original neutral presets as a fallback for synthetic palettes
// (gallery/smoke tests) and older installations without a .colors file.
inline const Scheme &legacy(ProfileMode mode)
{
    static const Scheme dark{ProfileMode::Dark,QColor("#252525"),QColor("#1c1c1c"),QColor("#353535"),
        QColor("#353535"),QColor("#ededed"),QColor("#454545"),QColor("#3c3c3c"),QColor("#424242"),
        QColor("#555555"),QColor("#49616f"),QColor("#b8b8b8")};
    static const Scheme light{ProfileMode::Light,QColor("#ededed"),QColor("#ffffff"),QColor("#dedede"),
        QColor("#dedede"),QColor("#262626"),QColor("#e1e1e1"),QColor("#f3f3f3"),QColor("#ebebeb"),
        QColor("#d2d2d2"),QColor("#d5e4ed"),QColor("#a0a0a0")};
    return mode==ProfileMode::Dark?dark:light;
}

// Resolve the user's selected scheme once, then reload on config/file
// changes (including atomic replacements). No disk reads on paint paths.
class SchemeCache {
public:
    SchemeCache() {
        QObject::connect(&watcher,&QFileSystemWatcher::fileChanged,&watcher,[this]{reload();});
        QObject::connect(&watcher,&QFileSystemWatcher::directoryChanged,&watcher,[this]{reload();});
        reload();
    }
    void reload() {
        id=selectedColorScheme();
        const auto mode=abstractSchemeProfile(id);
        const auto path=mode?QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                            QStringLiteral("color-schemes/")+id+QStringLiteral(".colors")):QString();
        colors=path.isEmpty()?std::nullopt:readScheme(path,*mode);
        const auto globals=QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/kdeglobals";
        QStringList paths{globals,QFileInfo(globals).absolutePath()};
        const auto userSchemes=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)+"/color-schemes";
        paths<<userSchemes;
        if(!path.isEmpty())paths<<path<<QFileInfo(path).absolutePath();
        auto watched=watcher.files()+watcher.directories();
        for(const auto &old:watched)if(!paths.contains(old))watcher.removePath(old);
        for(const auto &p:paths)
            if(QFileInfo::exists(p) && !watcher.files().contains(p) && !watcher.directories().contains(p))
                watcher.addPath(p);
    }
    QString id;
    std::optional<Scheme> colors;
private:
    QFileSystemWatcher watcher;
};
inline SchemeCache &selected()
{
    static SchemeCache cache;
    return cache;
}
inline const Scheme *match(const QPalette &p)
{
    const auto &cache=selected();
    if(cache.colors && cache.colors->matches(p))return &*cache.colors;
    for(auto mode:{ProfileMode::Dark,ProfileMode::Light}) {
        const auto &scheme=legacy(mode);
        if(scheme.matches(p))return &scheme;
    }
    return nullptr;
}
inline const Scheme *matchHeader(const QColor &bg,const QColor &ink)
{
    const auto &cache=selected();
    if(cache.colors && bg==cache.colors->header(true) && ink==cache.colors->text(true))return &*cache.colors;
    for(auto mode:{ProfileMode::Dark,ProfileMode::Light}) {
        const auto &scheme=legacy(mode);
        if(bg==scheme.header(true) && ink==scheme.text(true))return &scheme;
    }
    return nullptr;
}
inline void applyInactive(QPalette &p,const Scheme &scheme)
{
    const auto set=[&](QPalette::ColorRole role,const QColor &c) {p.setColor(QPalette::Inactive,role,c);};
    set(QPalette::Window,scheme.inactiveWindow);
    set(QPalette::Base,scheme.inactiveBase);
    set(QPalette::AlternateBase,scheme.inactiveAlternate);
    set(QPalette::Button,scheme.inactiveHeader);
    set(QPalette::ToolTipBase,scheme.inactiveHeader);
    set(QPalette::Highlight,scheme.inactiveHighlight);
    for(auto role:{QPalette::WindowText,QPalette::Text,QPalette::ButtonText,
                   QPalette::ToolTipText,QPalette::PlaceholderText,QPalette::HighlightedText,
                   QPalette::BrightText,QPalette::Link,QPalette::LinkVisited})
        set(role,scheme.inactiveText);
}
inline void applyInactive(QPalette &p)
{
    if(const auto *scheme=match(p))applyInactive(p,*scheme);
}
}
