// SPDX-License-Identifier: GPL-3.0-or-later
#include <KDecoration3/Decoration>
#include "../common/abstractpalette.h"
#include "../common/adaptivebutton.h"
#include "../common/decorationsettings.h"
#include <KDecoration3/DecorationButton>
#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationSettings>
#include <KDecoration3/DecorationShadow>
#include <KDecoration3/DecoratedWindow>
#include <KPluginFactory>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QtMath>
#include <QSettings>
#include <QStandardPaths>
#include <QFontMetrics>
#include <QTimer>
#include <QFileSystemWatcher>
#include <QFileInfo>
#include <QRegion>
#include <QImage>
#include <QIcon>
#include <QPalette>
#include <algorithm>
#include <array>
#include <cmath>

namespace Abstract {
using namespace KDecoration3;
namespace {
QColor mix(const QColor &a,const QColor &b,qreal f) {
    return QColor::fromRgbF(a.redF()*(1-f)+b.redF()*f,
                           a.greenF()*(1-f)+b.greenF()*f,
                           a.blueF()*(1-f)+b.blueF()*f);
}
QString confPath(const QString &name) {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/"+name;
}
// QSettings writes the INI atomically, which can remove a file watch.
// Watch the containing directory as well, and restore the file watch after
// replacement. One debounced watcher serves all existing decorations.
class DecorationConfigWatcher {
public:
    DecorationConfigWatcher()
        : path(confPath("abstractdecorationrc"))
    {
        const auto directory=QFileInfo(path).absolutePath();
        watcher.addPath(directory);
        timer.setSingleShot(true);
        timer.setInterval(75);
        QObject::connect(&watcher,&QFileSystemWatcher::fileChanged,&timer,[this]{
            rearm();timer.start();
        });
        QObject::connect(&watcher,&QFileSystemWatcher::directoryChanged,&timer,[this]{
            if (!watcher.files().contains(path) && QFileInfo::exists(path)) {
                rearm();timer.start();
            }
        });
        QObject::connect(&timer,&QTimer::timeout,&timer,[this]{rearm();});
        rearm();
    }
    QTimer timer;
private:
    void rearm() {
        if (QFileInfo::exists(path) && !watcher.files().contains(path))
            watcher.addPath(path);
    }
    QString path;
    QFileSystemWatcher watcher;
};
DecorationConfigWatcher &configWatcher() {
    static DecorationConfigWatcher watcher;
    return watcher;
}
struct Parameters {
    int height=32, radius=6, border=1, elevation=2;
    int shadowActive=38, shadowInactive=19;
    std::array<TitlebarValue,2> titlebars{titlebarDefaults(ProfileMode::Dark),titlebarDefaults(ProfileMode::Light)};
    QString alignment="Center";
    bool operator==(const Parameters &) const = default;
    void load() {
        QSettings cfg(confPath("abstractdecorationrc"),QSettings::IniFormat);
        cfg.sync();
        cfg.beginGroup("Decoration");
        auto number=[&](const char *key,int fallback,int lo,int hi){return std::clamp(cfg.value(QLatin1String(key),fallback).toInt(),lo,hi);};
        height=number("TitleHeight",32,28,48);radius=number("CornerRadius",6,0,12);
        border=number("BorderWidth",1,0,3);elevation=number("Elevation",2,0,4);
        for(auto mode:{ProfileMode::Dark,ProfileMode::Light})
            titlebars[size_t(mode)]=readTitlebarValue(cfg,mode);
        shadowActive=number("ActiveShadowOpacity",38,0,60);shadowInactive=number("InactiveShadowOpacity",19,0,60);
        alignment=cfg.value("TitleAlignment","Center").toString();
        QSettings kwin(confPath("kwinrc"),QSettings::IniFormat);
        for(auto mode:{ProfileMode::Dark,ProfileMode::Light}) {
            auto &title=titlebars[size_t(mode)];
            title.blur &= kwin.value("Plugins/blurEnabled",true).toBool();
            if(qEnvironmentVariable("XDG_SESSION_TYPE")=="x11") {
                const bool compositing=kwin.value("Compositing/Enabled",true).toBool();
                title.blur &= compositing; title.transparent &= compositing;
            }
            if(!cfg.contains(titlebarKey(mode,"Transparent")) && !cfg.contains("Transparent"))
                title.transparent=title.blur;
        }
    }
};
// Nine-slice texture; analytic falloff around a small rounded box. Cached per state.
std::shared_ptr<DecorationShadow> makeShadow(int radius,int spread,int offset,int intensity) {
    if(intensity==0)return {};
    const int padding=spread*2+offset+3;
    const int box=radius*2+8;
    const int dim=padding*2+box;
    QImage img(dim,dim,QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    auto signedDist=[&](double x,double y,double dy){
        double dx=std::abs(x-dim/2.0)-(box/2.0-radius);
        double ddy=std::abs(y-dim/2.0-dy)-(box/2.0-radius);
        return std::hypot(qMax(dx,0.0),qMax(ddy,0.0))+qMin(qMax(dx,ddy),0.0)-radius;
    };
    for(int y=0;y<dim;y++) {
        QRgb *line=reinterpret_cast<QRgb *>(img.scanLine(y));
        for(int x=0;x<dim;x++) {
            double outside=signedDist(x+.5,y+.5,0);
            double distance=qMax(0.0,signedDist(x+.5,y+.5,offset));
            double a=std::exp(-.5*std::pow(distance/qMax(1.,spread/2.0),2))*
                     std::clamp(outside+.75,0.,1.)*(intensity/100.);
            line[x]=qRgba(0,0,0,qRound(a*255));
        }
    }
    auto ret=std::make_shared<DecorationShadow>();
    ret->setPadding(QMarginsF(padding,padding,padding,padding));
    ret->setInnerShadowRect(QRectF(dim/2,dim/2,1,1));
    ret->setShadow(img);return ret;
}
}
class Frame;
class Button final : public DecorationButton {
    Q_OBJECT
public:
    Button(DecorationButtonType type,Decoration *decoration,QObject *parent)
        : DecorationButton(type,decoration,parent) { setGeometry(QRectF(0,0,26,26)); }
    static DecorationButton *create(DecorationButtonType type,Decoration *decoration,QObject *parent) {
        return new Button(type,decoration,parent);
    }
    void paint(QPainter *p,const QRectF &region) override;
};
class Frame final : public Decoration {
    Q_OBJECT
public:
    Frame(QObject *parent,const QVariantList &args):Decoration(parent,args){}
    bool init() override {
        parameters.load();
        left=new DecorationButtonGroup(DecorationButtonGroup::Position::Left,this,&Button::create);
        right=new DecorationButtonGroup(DecorationButtonGroup::Position::Right,this,&Button::create);
        for(auto *g:{left,right}) {
            g->setSpacing(4);
            connect(g,&DecorationButtonGroup::geometryChanged,this,[this]{schedule();});
        }
        auto *win=window();
        connect(win,&DecoratedWindow::widthChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::heightChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::maximizedChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::maximizedHorizontallyChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::maximizedVerticallyChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::adjacentScreenEdgesChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::activeChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::paletteChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::shadedChanged,this,&Frame::schedule);
        connect(win,&DecoratedWindow::captionChanged,this,[this]{update();});
        connect(win,&DecoratedWindow::iconChanged,this,[this]{update();});
        auto s=settings();
        connect(s.get(),&DecorationSettings::fontChanged,this,&Frame::schedule);
        connect(s.get(),&DecorationSettings::decorationButtonsLeftChanged,this,&Frame::schedule);
        connect(s.get(),&DecorationSettings::decorationButtonsRightChanged,this,&Frame::schedule);
        connect(s.get(),&DecorationSettings::reconfigured,this,[this]{parameters.load();activeShadow.reset();inactiveShadow.reset();schedule();});
        connect(&configWatcher().timer,&QTimer::timeout,this,&Frame::reloadParameters);
        layout(); return true;
    }
    bool seamless() const {
        return window()->isMaximized()||window()->isMaximizedHorizontally()||
               window()->isMaximizedVertically()||window()->adjacentScreenEdges()!=Qt::Edges();
    }
    Palette::Mode abstractMode() const {
        const auto m=Palette::mode(window()->palette());
        if(m!=Palette::Mode::Other)return m;
        // A compositor may provide a header-specific rather than application
        // palette. The exact active Abstract header/ink pair identifies it.
        const auto bg=window()->color(ColorGroup::Active,ColorRole::TitleBar);
        const auto ink=window()->color(ColorGroup::Active,ColorRole::Foreground);
        for(auto candidate:{Palette::Mode::Light,Palette::Mode::Dark})
            if(bg==Palette::header(candidate,true) && ink==Palette::text(candidate,true))return candidate;
        return Palette::Mode::Other;
    }
    QColor titleColor() const {
        const auto m=abstractMode();
        if(m!=Palette::Mode::Other)return Palette::header(m,window()->isActive());
        const auto g=window()->isActive()?ColorGroup::Active:ColorGroup::Inactive;
        return window()->color(g,ColorRole::TitleBar);
    }
    QColor textColor() const {
        const auto m=abstractMode();
        if(m!=Palette::Mode::Other)return Palette::text(m,window()->isActive());
        return window()->color(window()->isActive()?ColorGroup::Active:ColorGroup::Inactive,ColorRole::Foreground);
    }
    const TitlebarValue &titlebarValues() const {
        const auto mode=abstractMode();
        const bool dark=mode==Palette::Mode::Dark ||
            (mode==Palette::Mode::Other && titleColor().lightness()<128);
        return parameters.titlebars[size_t(dark?ProfileMode::Dark:ProfileMode::Light)];
    }
    int titleOpacity() const {
        const auto &title=titlebarValues();
        return title.transparent?title.opacity:100;
    }
    void paint(QPainter *p,const QRectF &damage) override {
        const QRectF frame=rect();
        if(frame.width()<=0||frame.height()<=0)return;
        const qreal r=seamless()?0:parameters.radius;
        const qreal h=borderTop();
        const QColor title=titleColor();
        const bool active=window()->isActive();
        p->save(); p->setRenderHint(QPainter::Antialiasing);
        // Only the decoration is painted; never touch the client content.
        const QRectF cap(0,0,frame.width(),h);
        QPainterPath shape;shape.addRoundedRect(frame,r,r);
        p->setClipRect(damage,Qt::IntersectClip);
        QPainterPath bands; bands.addRect(cap);
        if(!seamless()&&parameters.border>0) {
            qreal b=parameters.border;
            bands.addRect(QRectF(0,h,b,qMax(0.0,frame.height()-h)));
            bands.addRect(QRectF(frame.width()-b,h,b,qMax(0.0,frame.height()-h)));
            bands.addRect(QRectF(0,frame.height()-b,frame.width(),b));
        }
        bands.setFillRule(Qt::WindingFill);
        p->setClipPath(bands,Qt::IntersectClip);
        // Clear previous alpha when focus/palette changes.
        p->setCompositionMode(QPainter::CompositionMode_Source);
        p->fillRect(frame,Qt::transparent);
        p->setCompositionMode(QPainter::CompositionMode_SourceOver);
        p->setClipPath(shape,Qt::IntersectClip);
        QColor glass=title;
        glass.setAlphaF(titleOpacity()/100.);
        p->fillRect(cap,glass);
        if(!seamless()) {
            const int elevation=active?parameters.elevation:qMin(1,parameters.elevation);
            if(elevation>0) {
                QColor highlight=Qt::white;highlight.setAlpha(active?(title.lightness()<128?42:120):22);
                p->setPen(QPen(highlight,1));p->drawLine(QPointF(r,.7),QPointF(frame.width()-r,.7));
            }
            QColor border=mix(title,textColor(),active?.30:.16);
            p->setPen(QPen(border,parameters.border));p->setBrush(Qt::NoBrush);
            if(parameters.border>0)p->drawRoundedRect(frame.adjusted(.5,.5,-.5,-.5),r,r);
        }
        QFont font=settings()->font();font.setWeight(QFont::Normal);p->setFont(font);p->setPen(textColor());
        const qreal lo=left->buttons().isEmpty()?10:left->geometry().right()+8;
        const qreal hi=right->buttons().isEmpty()?frame.width()-10:right->geometry().left()-8;
        QRectF available(lo,0,qMax(0.0,hi-lo),h);
        Qt::Alignment align=Qt::AlignVCenter;
        if(parameters.alignment=="Left")align|=Qt::AlignLeft;
        else if(parameters.alignment=="Right")align|=Qt::AlignRight;
        else {const qreal m=qMax(lo,frame.width()-hi); if(frame.width()>2*m)available=QRectF(m,0,frame.width()-2*m,h);align|=Qt::AlignHCenter;}
        if(available.width()>0)p->drawText(available,align|Qt::TextSingleLine,p->fontMetrics().elidedText(window()->caption(),Qt::ElideMiddle,int(available.width())));
        left->paint(p,damage);right->paint(p,damage);
        p->restore();
    }
private:
    void reloadParameters() {
        Parameters next;
        next.load();
        if (next==parameters) return;
        parameters=next;
        activeShadow.reset();inactiveShadow.reset();schedule();
    }
    void schedule() {
        if(pending)return;
        pending=true;
        QTimer::singleShot(0,this,[this]{pending=false;layout();});
    }
    void layout() {
        const bool flat=seamless();
        const qreal edge=flat?0:parameters.border;
        const int effectiveHeight=qMax(parameters.height,QFontMetrics(settings()->font()).height()+6);
        setBorders(QMarginsF(edge,effectiveHeight,edge,window()->isShaded()?0:edge));
        // The visual shadow is compositor-only. Do not let its outer halo
        // feel like a resize target: keep the invisible resize band within
        // three logical pixels of the visible frame, independent of shadow
        // size, strength, or activation state. Preserve the actual border.
        constexpr qreal resizeGrip=3.;
        setResizeOnlyBorders(flat?QMarginsF():QMarginsF(resizeGrip,resizeGrip,resizeGrip,resizeGrip));
#ifdef ABSTRACT_HAS_BORDER_RADIUS
        setBorderRadius(BorderRadius(flat?0.:qreal(parameters.radius)));
#endif
        const qreal width=window()->width()+edge*2;
        setTitleBar(QRectF(0,0,width,effectiveHeight));
        const int buttonSize=qMin(26,effectiveHeight-4);
        for(auto *g:{left,right})
            for(auto *b:g->buttons()) if(b->geometry().size()!=QSizeF(buttonSize,buttonSize)) b->setGeometry(QRectF(b->geometry().topLeft(),QSizeF(buttonSize,buttonSize)));
        left->setPos(QPointF(5,(effectiveHeight-buttonSize)/2.0));
        right->setPos(QPointF(qMax(0.0,width-right->geometry().width()-5),(effectiveHeight-buttonSize)/2.0));
        QPainterPath blurShape;blurShape.addRoundedRect(QRectF(0,0,width,effectiveHeight+parameters.radius),
                                                           flat?0:parameters.radius,flat?0:parameters.radius);
        const QRegion clip=QRegion(blurShape.toFillPolygon().toPolygon()).intersected(QRegion(0,0,qCeil(width),effectiveHeight));
        const auto &title=titlebarValues();
        setBlurRegion(title.transparent && title.blur ? clip : QRegion());
        setOpaque(!title.transparent && (flat||parameters.radius==0));
        if(flat)setShadow({});
        else {
            if(!activeShadow)activeShadow=makeShadow(parameters.radius,18,5,parameters.shadowActive);
            if(!inactiveShadow)inactiveShadow=makeShadow(parameters.radius,12,3,parameters.shadowInactive);
            setShadow(window()->isActive()?activeShadow:inactiveShadow);
        }
        update();
    }
    bool pending=false;
    Parameters parameters;
    DecorationButtonGroup *left=nullptr,*right=nullptr;
    std::shared_ptr<DecorationShadow> activeShadow,inactiveShadow;
};
void Button::paint(QPainter *p,const QRectF &region) {
    if(!isVisible()||!geometry().intersects(region))return;
    auto *frame=static_cast<Frame *>(decoration());
    // Reduce only the painted surface, preserving the original hit target and symbols.
    const QRectF r=geometry().adjusted(geometry().width()*.05,geometry().height()*.05,
                                       -geometry().width()*.05,-geometry().height()*.05);
    QColor ink=frame->textColor();
    QColor bg=mix(frame->titleColor(),ink,.03);
    if(isChecked())bg=mix(frame->titleColor(),ink,.25);
    if(isHovered())bg=mix(frame->titleColor(),ink,.24);
    if(isPressed())bg=mix(frame->titleColor(),ink,.34);
    if(type()==DecorationButtonType::Close&&(isHovered()||isPressed())){bg=QColor(isPressed()?"#a92330":"#c53543");ink=Qt::white;}
    if(!isEnabled()){bg=mix(frame->titleColor(),bg,.45);ink=mix(frame->titleColor(),ink,.40);}
    if(frame->titleOpacity()<100) {
        bg=adaptiveTint(frame->textColor(),isEnabled(),isPressed(),isChecked(),isHovered());
        // Preserve the familiar close warning color, but let glass show through.
        if(isEnabled() && type()==DecorationButtonType::Close && (isHovered()||isPressed())) {
            bg=QColor(isPressed()?"#a92330":"#c53543");
            bg.setAlphaF(isPressed()?.80:.65);
        }
    }
    p->save();p->setRenderHint(QPainter::Antialiasing);
    p->setCompositionMode(QPainter::CompositionMode_SourceOver);
    p->setPen(Qt::NoPen);p->setBrush(bg);p->drawRoundedRect(r,5.4,5.4);
    p->translate(r.center());
    p->setBrush(Qt::NoBrush);p->setPen(QPen(ink,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    auto line=[&](qreal x1,qreal y1,qreal x2,qreal y2){p->drawLine(QPointF(x1,y1),QPointF(x2,y2));};
    auto chevron=[&](qreal y,bool up){p->drawPolyline(QPolygonF{QPointF(-5,y+(up?3:-3)),QPointF(0,y),QPointF(5,y+(up?3:-3))});};
    switch(type()) {
    case DecorationButtonType::Close:line(-5,-5,5,5);line(5,-5,-5,5);break;
    case DecorationButtonType::Minimize:line(-5,3,5,3);break;
    case DecorationButtonType::Maximize:
        if(frame->window()->isMaximized()){p->drawRect(QRectF(-5,-2,7,7));line(-2,-5,5,-5);line(5,-5,5,2);line(5,2,2,2);}
        else p->drawRect(QRectF(-5,-5,10,10));break;
    case DecorationButtonType::Menu:
        frame->window()->icon().paint(p,QRect(-8,-8,16,16));break;
    case DecorationButtonType::ApplicationMenu:line(-6,-4,6,-4);line(-6,0,6,0);line(-6,4,6,4);break;
    case DecorationButtonType::KeepAbove:chevron(-5,true);chevron(1,true);break;
    case DecorationButtonType::KeepBelow:chevron(-1,false);chevron(5,false);break;
    case DecorationButtonType::OnAllDesktops:p->drawEllipse(QPointF(0,0),5,5);if(isChecked()){p->setBrush(ink);p->drawEllipse(QPointF(0,0),2,2);}break;
    case DecorationButtonType::Shade:line(-5,-5,5,-5);chevron(0,!isChecked());break;
    case DecorationButtonType::ContextHelp:p->drawText(QRectF(-7,-8,14,16),Qt::AlignCenter,"?");break;
    default:p->drawEllipse(QPointF(0,0),3,3);break;
    }
    p->restore();
}
}
K_PLUGIN_FACTORY_WITH_JSON(AbstractDecorationFactory,"abstract.json",registerPlugin<Abstract::Frame>();)
#include "decoration.moc"
