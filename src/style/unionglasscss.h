// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "quickglass.h"
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QStringList>
#include <algorithm>

namespace Abstract::UnionGlassCss {
// Use Union's own element names. Rewriting the fill at the style level
// retains its native border, radius, shadow, foreground and interaction.
enum class Role { None, Drawer, Header, Card, ScrollTrack, ScrollThumb, Input, CheckedToolButton, ControlHandle, CheckedIndicator };

inline Role role(const QStringList &stack,QuickApplication application=QuickApplication::Discover)
{
    if(stack.isEmpty())return Role::None;
    const auto top=stack.first().trimmed().toLower();
    const auto nested=stack.mid(1).join(' ').toLower();
    for(const auto &state:{":hovered",":pressed",":highlighted"})
        if((top+" "+nested).contains(QString::fromLatin1(state)))return Role::None;
    if(nested.contains(".modal") || top.contains(".modal"))return Role::None;
    const auto full=top+" "+nested;
    const bool disabled=full.contains(":disabled");
    const bool checked=full.contains(":checked");
    const bool focus=full.contains(":active-focus") || full.contains(":visual-focus");
    const bool settings=application==QuickApplication::SystemSettings;
    const auto baseType=[](const QString &selector) {
        static const QRegularExpression first(R"(^\s*([a-z][a-z0-9-]*))");
        return first.match(selector).captured(1);
    };
    Role common=Role::None;
    bool subcontrolsOnly=true;
    for(const auto &selector:top.split(',')) {
        const auto firstType=baseType(selector);
        // Use the installed Union element contract. Never modify the
        // foreground/mask image of a checkbox or radio button, the filled
        // portion of a slider, or its tick marks. Do not select menu or item
        // delegates sharing the same upstream selector group.
        const bool slider=firstType=="slider" || firstType=="rangeslider";
        const bool checkable=firstType=="checkbox" || firstType=="radiobutton" || firstType=="switch";
        if(slider || checkable) {
            const auto path=selector+" "+nested;
            const auto childCount=path.count('>');
            static const QRegularExpression indicator(R"(>\s*indicator\b)");
            static const QRegularExpression handle(R"(>\s*handle\b)");
            const bool indicatorChild=indicator.match(path).hasMatch();
            const bool handleChild=handle.match(path).hasMatch();
            Role next=Role::None;
            if(slider) {
                if(childCount==0)next=Role::Input;
                if(childCount==1 && handleChild)next=Role::ControlHandle;
            } else {
                if(childCount==1 && indicatorChild)
                    next=checked?Role::CheckedIndicator:Role::Input;
                if(firstType=="switch" && childCount==2 && indicatorChild && handleChild)
                    next=Role::ControlHandle;
            }
            if(next==Role::None || (common!=Role::None && next!=common))return Role::None;
            common=next;
            continue;
        }
        subcontrolsOnly=false;
        // Union also allows a header delegate as a direct sub-element
        // of a HeaderView. Do not select its text/icon sub-elements.
        auto type=baseType(selector);
        if(selector.contains('>')) {
            const auto leaf=baseType(selector.section('>',-1).trimmed());
            if(type=="headerview" && leaf=="headerviewdelegate")type=leaf;
            else if(type=="scrollbar" && leaf=="handle")type="scrollbar-handle";
            else return Role::None;
        }
        Role next=Role::None;
        // Preserve the actual focus/checked indicator and its RGB. Only
        // text-input focus fills and checked tool-button fills may be
        // translucent. All other pressed/selected interactions stay native.
        const bool textInput=type=="textfield" || type=="textarea" || type=="searchfield";
        if((checked && type!="toolbutton") || (focus && !textInput))return Role::None;
        if(checked && type=="toolbutton")next=Role::CheckedToolButton;
        else if(type=="drawer" || type=="overlaydrawer")next=Role::Drawer;
        else if(type=="toolbar" || type=="applicationheader" || type=="navigationtabbar"
             || type=="headerview" || type=="headerviewdelegate")next=Role::Header;
        else if(type=="card" || type=="groupbox")next=Role::Card;
        else if(settings && type=="tabbar")next=Role::Header;
        else if(textInput || type=="toolbutton")next=Role::Input;
        else if(settings && (type=="combobox" || type=="spinbox" || type=="doublespinbox"
                             || type=="button" || type=="roundbutton"))
            next=Role::Input;
        else if(type=="scrollbar")next=Role::ScrollTrack;
        else if(type=="scrollbar-handle")next=Role::ScrollThumb;
        if(next==Role::None || (common!=Role::None && next!=common))return Role::None;
        common=next;
    }
    // Disabled ordinary input backgrounds may be glass too, but keep
    // the native disabled foreground and border. Other states are untouched;
    // importantly, disabled table-face toolbars are not interactive controls.
    if(disabled && common!=Role::Input && common!=Role::CheckedToolButton
       && common!=Role::ControlHandle && common!=Role::CheckedIndicator)return Role::None;
    if((common==Role::Input || common==Role::CheckedToolButton || common==Role::ControlHandle
        || common==Role::CheckedIndicator) && (top.contains(".popup") || nested.contains(".popup")
        || top.contains(".positive") || top.contains(".negative")
        || nested.contains(".positive") || nested.contains(".negative")
        || top.contains(".changed") || nested.contains(".changed")))return Role::None;
    if(subcontrolsOnly)return common;
    if(common==Role::ScrollTrack && nested.contains('>')) {
        // Do not change arrows or other subcontrols. Only the normal thumb.
        static const QRegularExpression handle(R"(>\s*handle\b)");
        return handle.match(nested).hasMatch()?Role::ScrollThumb:Role::None;
    }
    if(nested.contains('>')) {
        static const QRegularExpression headerDelegate(R"(>\s*headerviewdelegate\b)");
        if(common!=Role::Header || !headerDelegate.match(nested).hasMatch())return Role::None;
        // Never alter a further nested sub-element of the header delegate.
        if(nested.count('>')!=1)return Role::None;
    }
    // Nested element rules must not inherit the parent's role. State,
    // attribute and reverse ancestor selectors using & are all legitimate.
    for(const auto &s:stack.mid(1))if(!s.contains('&'))return Role::None;
    return common;
}

inline qreal alpha(Role role,const QuickProfile &profile)
{
    const auto opacity=[&](QuickRegion region) {
        const auto &v=profile[size_t(region)];
        return v.translucent()?v.opacity:100;
    };
    switch(role) {
    case Role::Drawer: return quickOverlayOpacity(opacity(QuickRegion::Window),opacity(QuickRegion::Navigation));
    case Role::Header: return quickOverlayOpacity(opacity(QuickRegion::Page),opacity(QuickRegion::Toolbar));
    case Role::Card: return quickOverlayOpacity(opacity(QuickRegion::Page),opacity(QuickRegion::Cards));
    case Role::CheckedToolButton:
    case Role::ControlHandle:
    case Role::CheckedIndicator:
        // Keep a visible minimum tint on selected indicators and draggable
        // handles. Opting out still restores native CSS.
        return opacity(QuickRegion::Inputs)==100?1.:
            qMax(.35,quickOverlayOpacity(opacity(QuickRegion::Page),opacity(QuickRegion::Inputs)));
    case Role::Input:
    case Role::ScrollTrack: return quickOverlayOpacity(opacity(QuickRegion::Page),opacity(QuickRegion::Inputs));
    case Role::ScrollThumb:
        // Keep a visible minimum tint on the thumb even at zero opacity.
        return qMax(.30,quickOverlayOpacity(opacity(QuickRegion::Page),opacity(QuickRegion::Inputs)));
    default:return 1.;
    }
}
inline QString rewrite(const QString &source,const QuickProfile &profile,
                       QuickApplication application=QuickApplication::Discover)
{
    // Match CSS delimiters outside strings/comments, retaining all original
    // selectors and declarations. Never change foreground or border colors,
    // or unrelated interactive state fills. Supports the nested Breeze CSS
    // files installed by Union, not arbitrary malformed CSS.
    static const QRegularExpression tokens(R"CSS(/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[{};])CSS");
    static const QRegularExpression comments(R"(/\*[\s\S]*?\*/)");
    static const QRegularExpression fill(R"(\bbackground-color\s*:\s*((?:var\(|mix\()[\s\S]*?\))\s*$)",
                                         QRegularExpression::CaseInsensitiveOption);
    QStringList stack;
    struct Edit { qsizetype start,length; QString value; };
    QList<Edit> edits;
    QString inputOverrides;
    qsizetype start=0;
    auto it=tokens.globalMatch(source);
    while(it.hasNext()) {
        const auto token=it.next();
        const auto marker=token.captured();
        if(marker.size()!=1)continue;
        const auto end=token.capturedStart();
        const auto segment=source.mid(start,end-start);
        if(marker=="{") {
            auto selector=segment;
            selector.remove(comments);
            stack.append(selector.trimmed());
        } else if(marker=="}") {
            if(!stack.isEmpty())stack.removeLast();
            // Keep the copied fills next to the original selector group so
            // subsequent overrides retain their original cascade order.
            if(stack.isEmpty() && !inputOverrides.isEmpty()) {
                edits.append({token.capturedEnd(),0,inputOverrides});
                inputOverrides.clear();
            }
        } else if(marker==";" && !stack.isEmpty()) {
            const auto currentRole=role(stack,application);
            const auto a=alpha(currentRole,profile);
            if(a<1.) {
                const auto declaration=fill.match(segment);
                if(declaration.hasMatch()) {
                    auto value=declaration.captured(1);
                    // The entire declaration is a color function. Preserve
                    // its dynamic palette resolution instead of baking RGB.
                    edits.append({start+declaration.capturedStart(1),declaration.capturedLength(1),
                        QStringLiteral("modify-color(%1 set-alpha %2)").arg(value,QString::number(a,'f',4))});
                }
            } else if(currentRole==Role::None && stack.first().contains(',')) {
                // Shared frame/button groups can include unrelated elements.
                // Keep original declarations and copy only the supported
                // input/checked-tool-button branches at their specificity.
                const auto declaration=fill.match(segment);
                for(const auto inputRole:{Role::Input,Role::CheckedToolButton,Role::ControlHandle,Role::CheckedIndicator}) {
                    QStringList inputs;
                    for(const auto &selector:stack.first().split(',')) {
                        auto branch=stack;
                        branch[0]=selector;
                        if(role(branch,application)==inputRole)inputs.append(selector.trimmed());
                    }
                    const auto inputAlpha=alpha(inputRole,profile);
                    if(declaration.hasMatch() && !inputs.isEmpty() && inputAlpha<1.) {
                        auto branch=stack;
                        branch[0]=inputs.join(", ");
                        inputOverrides+="\n"+branch.join(" { ")+" { background-color: "
                            +QStringLiteral("modify-color(%1 set-alpha %2);").arg(
                                declaration.captured(1),QString::number(inputAlpha,'f',4))
                            +QString(branch.size(),QChar('}'))+"\n";
                    }
                }
            }
        }
        start=token.capturedEnd();
    }
    QString result=source;
    for(auto i=edits.crbegin();i!=edits.crend();++i)result.replace(i->start,i->length,i->value);
    // The distributed overlaydrawer rule has a later colorset=window
    // declaration of equal specificity to .modal. Keep that combination
    // solid even when the non-modal window-colorset rail is translucent.
    if(result!=source && source.contains("overlaydrawer") && source.contains(".modal")
        && source.contains("[colorset=\"window\"]") && alpha(Role::Drawer,profile)<1.)
        result+=QStringLiteral("\noverlaydrawer.modal[colorset=\"window\"] { background-color: var(--window-background-color); }\n");
    return result;
}

inline QString styleFor(QuickApplication application,ProfileMode mode,const QuickProfile &profile)
{
    // Use the installed style as the template (including images and future
    // upstream updates). No shell command, elevation, or global preference.
    const auto metadata=QStandardPaths::locate(QStandardPaths::GenericDataLocation,
        QStringLiteral("union/styles/breeze/metadata.json"));
    if(metadata.isEmpty())return {};
    const QDir origin=QFileInfo(metadata).absoluteDir();
    if(!QFileInfo::exists(origin.filePath("contents/css/style.css")))return {};
    struct File { QString path; QByteArray bytes; };
    QList<File> files;
    qsizetype total=0;
    bool modified=false;
    QDirIterator entries(origin.absolutePath(),QDir::Files|QDir::NoDotAndDotDot,QDirIterator::Subdirectories);
    while(entries.hasNext()) {
        QFile file(entries.next());
        if(!file.open(QIODevice::ReadOnly) || file.size()>8*1024*1024)return {};
        auto bytes=file.readAll();
        total+=bytes.size();
        if(total>64*1024*1024)return {};
        const auto relative=origin.relativeFilePath(file.fileName());
        if(relative.startsWith("contents/css/") && relative.endsWith(".css")) {
            const auto styled=rewrite(QString::fromUtf8(bytes),profile,application).toUtf8();
            modified|=styled!=bytes;
            bytes=styled;
        }
        files.append({relative,bytes});
    }
    if(!modified)return {};
    // Content-addressed directories are immutable, so concurrent launches
    // cannot see a partially updated style. Reuse an identical variant.
    std::sort(files.begin(),files.end(),[](const File &a,const File &b){return a.path<b.path;});
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArrayLiteral("abstract-union-glass-v1"));
    for(const auto &file:files) {
        hash.addData(file.path.toUtf8());hash.addData(QByteArrayLiteral("\0"));
        hash.addData(file.bytes);hash.addData(QByteArrayLiteral("\0"));
    }
    const auto id=QStringLiteral("abstract-glass-%1-%2-%3").arg(QString::fromLatin1(quickAppKeys[size_t(application)]).toLower(),
        mode==ProfileMode::Dark?QStringLiteral("dark"):QStringLiteral("light"),
        QString::fromLatin1(hash.result().toHex().left(16)));
    const QDir root(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)+"/union/styles");
    const auto destination=root.filePath(id);
    if(QFileInfo::exists(destination+"/contents/css/style.css") &&
       QFileInfo::exists(destination+"/metadata.json"))return id;
    if(!QDir().mkpath(root.absolutePath()))return {};
    QTemporaryDir stage(root.filePath(".abstract-stage-XXXXXX"));
    if(!stage.isValid())return {};
    for(auto &file:files) {
        if(file.path=="metadata.json") {
            auto doc=QJsonDocument::fromJson(file.bytes);
            if(!doc.isObject())return {};
            auto object=doc.object();
            auto plugin=object.value("KPlugin").toObject();
            plugin.insert("Id",id);
            plugin.insert("Name",QStringLiteral("Abstract glass — %1 (%2)").arg(
                QString::fromLatin1(quickAppKeys[size_t(application)]),mode==ProfileMode::Dark?QStringLiteral("Dark"):QStringLiteral("Light")));
            plugin.insert("Description",QStringLiteral("Generated from the installed Breeze Union style and the Abstract glass profile."));
            object.insert("KPlugin",plugin);
            file.bytes=QJsonDocument(object).toJson();
        }
        const auto path=QDir(stage.path()).filePath(file.path);
        if(!QDir().mkpath(QFileInfo(path).absolutePath()))return {};
        QSaveFile out(path);
        if(!out.open(QIODevice::WriteOnly) || out.write(file.bytes)!=file.bytes.size() || !out.commit())return {};
    }
    if(!QDir().rename(stage.path(),destination)) {
        if(!QFileInfo::exists(destination+"/contents/css/style.css") ||
           !QFileInfo::exists(destination+"/metadata.json"))return {};
    }
    return id;
}
}
