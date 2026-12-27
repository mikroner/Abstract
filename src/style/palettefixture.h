// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDir>
#include <QFile>
#include <QPalette>

// A real KDE-style INI fixture, not a production palette whitelist.
namespace Abstract::Test {
inline bool writeFile(const QString &path,const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly|QIODevice::Truncate) && file.write(data)==data.size();
}
inline bool installScheme(const QString &root,const QString &id,bool light)
{
    if(!QDir().mkpath(root+"/data/color-schemes"))return false;
    const QByteArray dark=R"INI([Colors:Window]
BackgroundNormal=59,37,43
ForegroundNormal=241,230,233
[Colors:View]
BackgroundNormal=46,28,34
BackgroundAlternate=52,33,40
[Colors:Button]
BackgroundNormal=76,45,54
[Colors:Header]
BackgroundNormal=76,45,54
ForegroundNormal=241,230,233
[Colors:Selection]
BackgroundNormal=230,129,145
[Colors:Window][Inactive]
BackgroundNormal=91,69,75
[Colors:View][Inactive]
BackgroundNormal=78,60,66
BackgroundAlternate=84,65,72
[Colors:Header][Inactive]
BackgroundNormal=96,67,76
ForegroundNormal=184,184,184
[Colors:Selection][Inactive]
BackgroundNormal=103,75,84
)INI";
    const QByteArray pale=R"INI([Colors:Window]
BackgroundNormal=243,226,229
ForegroundNormal=53,37,43
[Colors:View]
BackgroundNormal=255,242,244
BackgroundAlternate=248,232,236
[Colors:Button]
BackgroundNormal=233,201,208
[Colors:Header]
BackgroundNormal=233,201,208
ForegroundNormal=53,37,43
[Colors:Selection]
BackgroundNormal=166,61,82
[Colors:Window][Inactive]
BackgroundNormal=231,214,217
[Colors:View][Inactive]
BackgroundNormal=243,230,232
BackgroundAlternate=236,220,224
[Colors:Header][Inactive]
BackgroundNormal=215,187,194
ForegroundNormal=160,160,160
[Colors:Selection][Inactive]
BackgroundNormal=223,188,198
)INI";
    return writeFile(root+"/data/color-schemes/"+id+".colors",light?pale:dark)
        && writeFile(root+"/kdeglobals","[General]\nColorScheme="+id.toUtf8()+"\n");
}
inline QPalette tintedPalette(QPalette p,bool light)
{
    p.setColor(QPalette::Active,QPalette::Window,QColor(light?"#f3e2e5":"#3b252b"));
    p.setColor(QPalette::Active,QPalette::Base,QColor(light?"#fff2f4":"#2e1c22"));
    p.setColor(QPalette::Active,QPalette::Button,QColor(light?"#e9c9d0":"#4c2d36"));
    p.setColor(QPalette::Active,QPalette::WindowText,QColor(light?"#35252b":"#f1e6e9"));
    p.setColor(QPalette::Active,QPalette::AlternateBase,QColor(light?"#f8e8ec":"#342128"));
    return p;
}
}
