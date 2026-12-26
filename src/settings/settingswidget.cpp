// SPDX-License-Identifier: GPL-3.0-or-later
#include "settingswidget.h"
#include "percentedit.h"
#include <QApplication>
#include <QTabWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPalette>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QSignalBlocker>
#include <QThread>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>
#include <array>
#include <algorithm>

namespace {
QString configPath(const QString &name)
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/" + name;
}

constexpr std::array<const char *, 2> modes{"Dark", "Light"};
constexpr std::array<const char *, 4> keys{"panel", "popup", "tooltip", "osd"};
constexpr std::array<const char *, 4> labels{
    "Panel (including floating)", "Launcher and shared popups",
    "Plasma tooltips", "On-screen display background"
};

// A mixed selection is displayed as indeterminate; one click enables all,
// and a second click disables all. Never cycle through a mixed state by hand.
class EnableAllCheckBox final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;
protected:
    void nextCheckState() override
    {
        setCheckState(checkState()==Qt::Checked?Qt::Unchecked:Qt::Checked);
    }
};

QString bulkKey(size_t page)
{
    constexpr std::array<const char *,5> fixed{"Plasma","Decoration","Dolphin","GlobalWidgets","Konsole"};
    return QString::fromLatin1(page<fixed.size()?fixed[page]:Abstract::quickAppKeys[page-fixed.size()]);
}

QLabel *note(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}

bool run(const QString &command, const QStringList &args, QString &error)
{
    QProcess process;
    process.start(command, args);
    if (!process.waitForStarted(3000)) {
        error = process.errorString();
        return false;
    }
    if (!process.waitForFinished(15000)) {
        process.kill();
        process.waitForFinished(3000);
        error = QObject::tr("The command timed out: %1").arg(command);
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        if (error.isEmpty()) error = QString::fromLocal8Bit(process.readAllStandardOutput()).trimmed();
        if (error.isEmpty()) error = QObject::tr("Command failed: %1").arg(command);
        return false;
    }
    return true;
}
}

namespace Abstract {
SettingsWidget::SettingsWidget(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    auto *profileRow = new QHBoxLayout;
    profileRow->addWidget(new QLabel(tr("Theme profile:")));
    m_profileSelector = new QComboBox;
    m_profileSelector->setObjectName("ClientProfile");
    m_profileSelector->addItems({tr("Abstract Dark"),tr("Abstract Light")});
    profileRow->addWidget(m_profileSelector);
    auto *reset = new QPushButton(tr("Reset selected profile"));
    reset->setAutoDefault(false);
    profileRow->addWidget(reset);
    profileRow->addStretch();
    layout->addLayout(profileRow);
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs);
    m_plasmaPages=new QStackedWidget;
    tabs->addTab(m_plasmaPages,tr("Plasma"));
    for (int mode = 0; mode < 2; ++mode) {
        auto *page = new QWidget;
        auto *form = new QFormLayout(page);
        m_plasmaPages->addWidget(page);
        auto &controls = m_plasma[mode];
        for (size_t i = 0; i < keys.size(); ++i) {
            auto *row = new QHBoxLayout;
            auto *enabled = controls.enabled[i] = new QCheckBox(tr("Transparent"));
            auto *opacity = controls.opacity[i] = makePercentEdit(0);
            opacity->setObjectName(QString::fromLatin1(modes[mode])+QString::fromLatin1(keys[i])+"Opacity");
            opacity->setAccessibleName(tr(labels[i])+" — "+tr("Opacity (%)"));
            opacity->setToolTip(tr("Background opacity; 100% is opaque."));
            row->addWidget(enabled);
            row->addStretch();
            row->addWidget(opacity);
            connect(enabled, &QCheckBox::toggled, this, &SettingsWidget::updateChanged);
            form->addRow(tr(labels[i]), row);
        }
        controls.blur = new QCheckBox(tr("Enable blur behind Plasma surfaces"));
        connect(controls.blur, &QCheckBox::toggled, this, &SettingsWidget::updateChanged);
        form->addRow(controls.blur);
        controls.blurStrength = makePercentEdit(0);
        controls.blurStrength->setObjectName(QString::fromLatin1(modes[mode])+"BlurStrength");
        controls.blurStrength->setToolTip(tr("KWin global strength while this Abstract color scheme is active; 0% is the minimum blur step."));
        form->addRow(tr("KWin blur strength (%):"),controls.blurStrength);
        form->insertRow(0,makePageTools(0,mode,0,
            std::vector<QCheckBox *>(controls.enabled.begin(),controls.enabled.end()),
            std::vector<PercentEdit *>(controls.opacity.begin(),controls.opacity.end())));
        form->addRow(note(tr("Kickoff shares its background with other Plasma popups. Blur applies to the whole Plasma style. The dedicated OSD asset may not be used by every Plasma version. Solid panel mode overrides transparency.")));
    }

    m_decorationPages=new QStackedWidget;
    tabs->addTab(m_decorationPages,tr("Window decoration"));
    for(int mode=0;mode<2;++mode) {
        auto *page=new QWidget;
        auto *df=new QFormLayout(page);
        m_decorationPages->addWidget(page);
        auto &c=m_decoration[mode];
        c.enabled=new QCheckBox(tr("Transparent titlebar"));
        c.enabled->setObjectName(mode==0?"transparentTitlebar":"LightTransparentTitlebar");
        c.blur=new QCheckBox(tr("Blur behind titlebar"));
        c.opacity=makePercentEdit(45);
        c.opacity->setObjectName(QString::fromLatin1(modes[mode])+"TitlebarOpacity");
        df->addRow(makePageTools(1,mode,45,{c.enabled},{c.opacity}));
        df->addRow(tr("Titlebar opacity (%):"),c.opacity);
        df->addRow(c.blur);
        connect(c.enabled,&QCheckBox::toggled,c.blur,&QWidget::setEnabled);
        connect(c.enabled,&QCheckBox::toggled,this,&SettingsWidget::updateChanged);
        connect(c.blur,&QCheckBox::toggled,this,&SettingsWidget::updateChanged);
        df->addRow(note(tr("Translucent titlebars will not match opaque toolbars. KWin's Blur effect is required for blur. Changes are applied to existing Abstract decorations after saving.")));
    }

    auto *dolphin = new QWidget;
    auto *dg = new QGridLayout(dolphin);
    tabs->addTab(dolphin, tr("Dolphin"));
    dg->addWidget(new QLabel(tr("Region")), 1, 0);
    dg->addWidget(new QLabel(tr("Transparent")), 1, 1);
    dg->addWidget(new QLabel(tr("Opacity (%)")), 1, 2);
    dg->addWidget(new QLabel(tr("Blur")), 1, 3);
    const std::array<const char *, DolphinSurfaceCount> dolphinLabels{
        "Menu bar", "Toolbar", "Address bar", "Tab strip", "Sidebar backgrounds",
        "File view", "Status bar", "Search bar", "Filter bar", "Selection mode bars", "Popup menus and dropdowns", "Alternating rows (override)"
    };
    std::vector<QCheckBox *> dolphinChecks;
    std::vector<PercentEdit *> dolphinSpins;
    for (size_t i = 0; i < DolphinSurfaceCount; ++i) {
        auto &c = m_dolphin[i];
        c.enabled = new QCheckBox;
        c.enabled->setObjectName(QString::fromLatin1(dolphinKeys[i]) + "Transparent");
        c.enabled->setAccessibleName(tr(dolphinLabels[i]) + " — " + tr("Transparent"));
        c.blur = new QCheckBox;
        c.blur->setAccessibleName(tr(dolphinLabels[i]) + " — " + tr("Blur"));
        c.opacity = makePercentEdit(30);
        c.opacity->setObjectName(QString::fromLatin1(dolphinKeys[i])+"Opacity");
        c.opacity->setAccessibleName(tr(dolphinLabels[i]) + " — " + tr("Opacity (%)"));
        dolphinChecks.push_back(c.enabled);dolphinSpins.push_back(c.opacity);
        dg->addWidget(new QLabel(tr(dolphinLabels[i])), int(i)+2, 0);
        dg->addWidget(c.enabled, int(i)+2, 1, Qt::AlignHCenter);
        dg->addWidget(c.opacity, int(i)+2, 2);
        if(i==size_t(DolphinSurface::AlternatingRows)) {
            c.blur->hide();
            dg->addWidget(new QLabel(tr("Inherited")),int(i)+2,3,Qt::AlignHCenter);
        } else dg->addWidget(c.blur, int(i)+2, 3, Qt::AlignHCenter);
        connect(c.enabled, &QCheckBox::toggled, c.blur, &QWidget::setEnabled);
        connect(c.enabled, &QCheckBox::toggled, this, &SettingsWidget::updateChanged);
        connect(c.blur, &QCheckBox::toggled, this, &SettingsWidget::updateChanged);
    }
    dg->addWidget(makePageTools(2,-1,30,dolphinChecks,dolphinSpins),0,0,1,4);
    dg->addWidget(note(tr("Experimental: applies only to Dolphin using Abstract. Restart Dolphin after saving. Alternate row override requires transparent File view; leave it off for the existing adaptive tint. Requires desktop compositing; blur also requires KWin's Blur effect. Control backgrounds adapt automatically to transparent regions; icons and text remain opaque.")),
                  int(DolphinSurfaceCount)+2, 0, 1, 4);
    dg->setRowStretch(int(DolphinSurfaceCount)+3, 1);

    auto *applications=new QWidget;
    auto *appLayout=new QVBoxLayout(applications);
    tabs->addTab(applications,tr("Qt Widgets"));
    auto *scope=new QComboBox;
    scope->setAccessibleName(tr("Application scope"));
    scope->addItems({tr("Global defaults"),tr("Konsole")});
    appLayout->addWidget(scope);
    auto *appPages=new QStackedWidget;
    appLayout->addWidget(appPages);
    connect(scope,&QComboBox::currentIndexChanged,appPages,&QStackedWidget::setCurrentIndex);
    const std::array<const char *,widgetRegions.size()> widgetLabels{
        "Menu bar","Toolbar","Tab strip","Docked item views","Status bar","Search bar (Konsole)", "Popup menus and dropdowns"
    };
    for(int page=0;page<2;++page) {
        auto *panel=new QWidget;
        auto *panelLayout=new QVBoxLayout(panel);
        panelLayout->setContentsMargins(0,0,0,0);
        appPages->addWidget(panel);
        if(page==0) {
            panelLayout->addWidget(note(tr("Experimental common regions in Konsole, Kate, KWrite, Ark, Okular, Gwenview and KCalc. Dolphin retains its own settings. Dialogs and application content are not changed. See the Kirigami tab for supported Qt Quick applications.")));
        } else {
            m_konsoleOverride=new QCheckBox(tr("Override global defaults for Konsole"));
            m_konsoleOverride->setObjectName("KonsoleOverride");
            panelLayout->addWidget(m_konsoleOverride);
            panelLayout->addWidget(note(tr("Konsole controls terminal opacity and main-window blur in its own profile. Abstract controls the chrome backgrounds and can blur separate popup windows. Leave the override unchecked to inherit global defaults (the disabled rows retain your custom settings).")));
        }
        auto *gridWidget=new QWidget;
        panelLayout->addWidget(gridWidget);
        if(page==1)m_konsoleGrid=gridWidget;
        auto *grid=new QGridLayout(gridWidget);
        grid->setContentsMargins(0,0,0,0);
        grid->addWidget(new QLabel(tr("Region")),1,0);
        grid->addWidget(new QLabel(tr("Transparent")),1,1);
        grid->addWidget(new QLabel(tr("Opacity (%)")),1,2);
        grid->addWidget(new QLabel(tr("Blur")),1,3);
        std::vector<QCheckBox *> checks;
        std::vector<PercentEdit *> spins;
        for(size_t row=0;row<widgetRegions.size();++row) {
            auto &c=m_widgets[size_t(page)][row];
            const auto region=widgetRegions[row];
            const auto name=(page==0?QStringLiteral("Global"):QStringLiteral("Konsole"))
                +QString::fromLatin1(dolphinKeys[size_t(region)]);
            c.enabled=new QCheckBox;
            c.enabled->setObjectName(name+"Transparent");
            c.enabled->setAccessibleName(tr(widgetLabels[row])+" — "+tr("Transparent"));
            c.opacity=makePercentEdit(30);
            checks.push_back(c.enabled);spins.push_back(c.opacity);
            c.opacity->setObjectName(name+"Opacity");
            c.opacity->setAccessibleName(tr(widgetLabels[row])+" — "+tr("Opacity"));
            c.blur=new QCheckBox(gridWidget);
            c.blur->setObjectName(name+"Blur");
            c.blur->setAccessibleName(tr(widgetLabels[row])+" — "+tr("Blur"));
            grid->addWidget(new QLabel(tr(widgetLabels[row])),int(row)+2,0);
            grid->addWidget(c.enabled,int(row)+2,1,Qt::AlignHCenter);
            grid->addWidget(c.opacity,int(row)+2,2);
            if(page==1 && region!=DolphinSurface::Popup) {
                c.blur->hide();
                auto *profile=new QLabel(tr("Profile"));
                profile->setToolTip(tr("The active Konsole profile controls main-window blur."));
                grid->addWidget(profile,int(row)+2,3,Qt::AlignHCenter);
            } else grid->addWidget(c.blur,int(row)+2,3,Qt::AlignHCenter);
            connect(c.enabled,&QCheckBox::toggled,this,&SettingsWidget::updateWidgetControls);
            connect(c.enabled,&QCheckBox::toggled,this,&SettingsWidget::updateChanged);
            connect(c.blur,&QCheckBox::toggled,this,&SettingsWidget::updateChanged);
        }
        grid->addWidget(makePageTools(size_t(page)+3,-1,30,checks,spins),0,0,1,4);
        panelLayout->addStretch();
    }
    connect(m_konsoleOverride,&QCheckBox::toggled,this,&SettingsWidget::updateWidgetControls);
    connect(m_konsoleOverride,&QCheckBox::toggled,this,&SettingsWidget::updateChanged);
    appLayout->addWidget(note(tr("Background tints adapt automatically. Restart affected applications after saving. No whole-window opacity is applied.")));

    auto *kirigami=new QWidget;
    auto *quickLayout=new QVBoxLayout(kirigami);
    tabs->addTab(kirigami,tr("Kirigami"));
    auto *quickScope=new QComboBox;
    quickScope->setAccessibleName(tr("Kirigami application"));
    quickScope->addItems({tr("Discover"),tr("System Monitor"),tr("Other supported Kirigami apps"),tr("System Settings")});
    quickLayout->addWidget(quickScope);
    auto *quickPages=new QStackedWidget;
    quickLayout->addWidget(quickPages);
    connect(quickScope,&QComboBox::currentIndexChanged,quickPages,&QStackedWidget::setCurrentIndex);
    const std::array<const char *,quickRegionCount> quickLabels{
        "Window background","Page background","Toolbars and tab strips","Persistent navigation drawer",
        "Cards and group boxes","Input fields","List row backgrounds"
    };
    for(size_t app=0;app<quickAppCount;++app) {
        auto *panel=new QWidget;
        auto *grid=new QGridLayout(panel);
        quickPages->addWidget(panel);
        grid->addWidget(new QLabel(tr("Region")),1,0);
        grid->addWidget(new QLabel(tr("Transparent")),1,1);
        grid->addWidget(new QLabel(tr("Opacity (%)")),1,2);
        grid->addWidget(new QLabel(tr("Blur")),1,3);
        std::vector<QCheckBox *> checks;
        std::vector<PercentEdit *> spins;
        for(size_t row=0;row<quickRegionCount;++row) {
            auto &c=m_quick[app][row];
            const auto prefix=QString::fromLatin1(quickAppKeys[app])+QString::fromLatin1(quickKeys[row]);
            c.enabled=new QCheckBox;
            c.enabled->setObjectName(prefix+"Transparent");
            c.enabled->setAccessibleName(tr(quickLabels[row])+" — "+tr("Transparent"));
            c.opacity=makePercentEdit(0);
            checks.push_back(c.enabled);spins.push_back(c.opacity);
            c.opacity->setObjectName(prefix+"Opacity");
            c.opacity->setAccessibleName(tr(quickLabels[row])+" — "+tr("Opacity"));
            c.blur=new QCheckBox;
            c.blur->setObjectName(prefix+"Blur");
            c.blur->setAccessibleName(tr(quickLabels[row])+" — "+tr("Blur"));
            grid->addWidget(new QLabel(tr(quickLabels[row])),int(row)+2,0);
            grid->addWidget(c.enabled,int(row)+2,1,Qt::AlignHCenter);
            grid->addWidget(c.opacity,int(row)+2,2);
            if(row>=size_t(QuickRegion::Cards)) {
                c.blur->hide();
                grid->addWidget(new QLabel(tr("Inherited")),int(row)+2,3,Qt::AlignHCenter);
            } else grid->addWidget(c.blur,int(row)+2,3,Qt::AlignHCenter);
            connect(c.enabled,&QCheckBox::toggled,c.blur,&QWidget::setEnabled);
            connect(c.enabled,&QCheckBox::toggled,this,&SettingsWidget::updateChanged);
            connect(c.blur,&QCheckBox::toggled,this,&SettingsWidget::updateChanged);
        }
        grid->addWidget(makePageTools(app+5,-1,0,checks,spins),0,0,1,4);
        grid->setRowStretch(int(quickRegionCount)+2,1);
    }
    quickLayout->addWidget(note(tr("Restart the selected application after saving or changing theme profile. Input fields opacity also controls supported internal scrollbars. In System Settings it covers supported buttons, spin boxes and closed dropdown fields. Open dropdowns retain their native background. Custom graphics, previews, unsupported controls and foregrounds remain untouched. Blur and opacity are applied where the rendering backend supports them.")));
    quickLayout->addStretch();

    auto *activation = new QFormLayout;
    m_activate = new QComboBox;
    m_activate->addItems({tr("Keep current Plasma style"), tr("Abstract Dark (Custom)"), tr("Abstract Light (Custom)")});
    activation->addRow(tr("Select on save:"), m_activate);
    layout->addLayout(activation);
    layout->addWidget(note(tr("Selecting a custom style also regenerates it from the installed Abstract assets. Client-region options apply to the supported Qt Widgets and Kirigami applications.")));
    connect(m_activate, &QComboBox::currentIndexChanged, this, &SettingsWidget::updateChanged);
    tabs->setCurrentIndex(0);
    connect(m_profileSelector,&QComboBox::currentIndexChanged,this,[this](int mode){
        stashProfile();
        showProfile(mode);
        updateChanged();
    });
    connect(reset,&QPushButton::clicked,this,[this]{resetProfile(m_profileMode);});
    load();
}

PercentEdit *SettingsWidget::makePercentEdit(int minimum)
{
    auto *edit=new PercentEdit(minimum);
    m_editors.push_back(edit);
    edit->setToolTip(tr("Type an integer from %1 to 100. Up/Down changes it by one percent.").arg(minimum));
    connect(edit,&QLineEdit::textChanged,this,&SettingsWidget::updateChanged);
    return edit;
}

QWidget *SettingsWidget::makePageTools(size_t page,int mode,int minimum,
                                     const std::vector<QCheckBox *> &checks,
                                     const std::vector<PercentEdit *> &spins)
{
    auto *tools=new QWidget;
    auto *row=new QHBoxLayout(tools);
    row->setContentsMargins(0,0,0,0);
    const auto name=(mode>=0?QString::fromLatin1(modes[mode]):QString())+bulkKey(page);
    if(checks.size()==1) {
        row->addWidget(checks.front()); // titlebar has only one surface
    } else {
        auto *master=new EnableAllCheckBox(tr("Enable all"));
        master->setObjectName(name+"EnableAll");
        master->setAccessibleName(tr("Enable or disable all transparency on this page"));
        master->setToolTip(tr("Turn every transparency checkbox on or off. Mixed selections are shown with a dash. Opacity and blur values are retained."));
        master->setTristate(true);
        const auto sync=[master,checks] {
            const auto checked=std::count_if(checks.begin(),checks.end(),[](auto *c){return c->isChecked();});
            const QSignalBlocker block(master);
            master->setCheckState(checked==0?Qt::Unchecked:
                size_t(checked)==checks.size()?Qt::Checked:Qt::PartiallyChecked);
        };
        for(auto *check:checks)connect(check,&QCheckBox::toggled,master,sync);
        connect(master,&QCheckBox::checkStateChanged,this,[this,master,checks,sync](Qt::CheckState state) {
            if(state==Qt::PartiallyChecked)return;
            commitEditors();
            {
                const QSignalBlocker block(master);
                for(auto *check:checks)check->setChecked(state==Qt::Checked);
                sync();
            }
            updateChanged();
        });
        row->addWidget(master);
        sync();
    }
    row->addStretch();
    row->addWidget(new QLabel(tr("Opacity (%):")));
    auto *bulk=makePercentEdit(minimum);
    bulk->setObjectName(name+"OverrideOpacity");
    bulk->setAccessibleName(tr("Opacity override for this page"));
    bulk->setToolTip(tr("Enter one value for all opacity fields on this page."));
    if(mode<0)m_bulk[0][page]=m_bulk[1][page]=bulk;
    else m_bulk[mode][page]=bulk;
    row->addWidget(bulk);
    auto *apply=new QPushButton(tr("Override all"));
    apply->setObjectName(name+"OverrideAll");
    apply->setAutoDefault(false);
    apply->setToolTip(tr("Copy this opacity to every opacity field on this page. Does not change enable or blur switches. Press Apply to save."));
    row->addWidget(apply);
    connect(apply,&QPushButton::clicked,this,[this,bulk,spins] {
        bulk->commit();
        const int value=bulk->value();
        for(auto *spin:spins)spin->setValue(value);
        updateChanged();
    });
    return tools;
}

void SettingsWidget::commitEditors()
{
    for(auto *edit:m_editors)edit->commit();
}

SettingsWidget::BulkValues SettingsWidget::bulkDefaults(int)
{
    BulkValues result{};
    result.fill(defaultOpacity);
    return result;
}

SettingsWidget::BulkValues SettingsWidget::bulkValues(int mode) const
{
    auto result=m_pendingBulk[mode];
    for(size_t page=0;page<bulkPageCount;++page)
        if(page<2 || mode==m_profileMode)
            result[page]=m_bulk[mode][page]->value();
    return result;
}

void SettingsWidget::setBulkValues(int mode,const BulkValues &values)
{
    m_pendingBulk[mode]=values;
    for(size_t page=0;page<bulkPageCount;++page)
        if(page<2 || mode==m_profileMode)
            m_bulk[mode][page]->setValue(values[page]);
}

SettingsWidget::PlasmaValues SettingsWidget::plasmaDefaults(int)
{
    PlasmaValues values{};
    values.surfaces = {{{true, defaultPanelOpacity}, {true, defaultOpacity},
                        {false, defaultOpacity}, {true, defaultOpacity}}};
    values.blur = true;
    values.blurStrength = defaultKWinBlurStrength;
    return values;
}

SettingsWidget::PlasmaValues SettingsWidget::plasmaValues(int mode) const
{
    PlasmaValues values{};
    const auto &c = m_plasma[mode];
    for (size_t i = 0; i < keys.size(); ++i)
        values.surfaces[i] = {c.enabled[i]->isChecked(), c.opacity[i]->value()};
    values.blur = c.blur->isChecked();
    values.blurStrength = c.blurStrength->value();
    return values;
}

void SettingsWidget::setPlasmaValues(int mode, const PlasmaValues &values)
{
    const auto &c = m_plasma[mode];
    for (size_t i = 0; i < keys.size(); ++i) {
        c.enabled[i]->setChecked(values.surfaces[i].enabled);
        c.opacity[i]->setValue(values.surfaces[i].opacity);
    }
    c.blur->setChecked(values.blur);
    c.blurStrength->setValue(values.blurStrength);
}

TitlebarValue SettingsWidget::decorationValues(int mode) const
{
    const auto &c=m_decoration[mode];
    return {c.enabled->isChecked(),c.blur->isChecked(),c.opacity->value()};
}

void SettingsWidget::setDecorationValues(int mode,const TitlebarValue &values)
{
    const auto &c=m_decoration[mode];
    c.enabled->setChecked(values.transparent);
    c.blur->setChecked(values.blur);
    c.opacity->setValue(values.opacity);
    c.blur->setEnabled(values.transparent);
}

DolphinValues SettingsWidget::dolphinValues() const
{
    DolphinValues values{};
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = {m_dolphin[i].enabled->isChecked(), m_dolphin[i].blur->isChecked(), m_dolphin[i].opacity->value()};
    return values;
}

void SettingsWidget::setDolphinValues(const DolphinValues &values)
{
    for (size_t i = 0; i < values.size(); ++i) {
        auto &c = m_dolphin[i];
        c.enabled->setChecked(values[i].enabled);
        c.blur->setChecked(values[i].blur);
        c.opacity->setValue(values[i].opacity);
        c.blur->setEnabled(values[i].enabled);
    }
}

WidgetValues SettingsWidget::widgetValues() const
{
    WidgetValues values;
    values.overrideKonsole=m_konsoleOverride->isChecked();
    for(size_t row=0;row<widgetRegions.size();++row) {
        const auto region=size_t(widgetRegions[row]);
        const auto read=[&](size_t scope) {
            const auto &c=m_widgets[scope][row];
            return DolphinSurfaceValue{c.enabled->isChecked(),c.blur->isChecked(),c.opacity->value()};
        };
        values.global[region]=read(0);
        values.konsole[region]=read(1);
    }
    return values;
}

void SettingsWidget::setWidgetValues(const WidgetValues &values)
{
    for(size_t row=0;row<widgetRegions.size();++row) {
        const auto region=size_t(widgetRegions[row]);
        for(size_t scope=0;scope<2;++scope) {
            const auto &v=scope==0?values.global[region]:values.konsole[region];
            const auto &c=m_widgets[scope][row];
            c.enabled->setChecked(v.enabled);
            c.opacity->setValue(v.opacity);
            c.blur->setChecked(v.blur);
        }
    }
    m_konsoleOverride->setChecked(values.overrideKonsole);
    updateWidgetControls();
}
void SettingsWidget::updateWidgetControls()
{
    if(!m_konsoleOverride || !m_konsoleGrid)return;
    const bool custom=m_konsoleOverride->isChecked();
    m_konsoleGrid->setEnabled(custom);
    for(size_t scope=0;scope<2;++scope)for(size_t row=0;row<widgetRegions.size();++row) {
        const auto &c=m_widgets[scope][row];
        if(!c.enabled)continue; // constructor may not have created every row
        const bool enabled=c.enabled->isChecked() && (scope==0 || custom);
        c.opacity->setEnabled(scope==0 || custom);
        c.blur->setEnabled(enabled && (scope==0 || widgetRegions[row]==DolphinSurface::Popup));
    }
}

QuickValues SettingsWidget::quickValues() const
{
    QuickValues result{};
    for(size_t app=0;app<quickAppCount;++app)for(size_t row=0;row<quickRegionCount;++row) {
        const auto &c=m_quick[app][row];
        result[app][row]={c.enabled->isChecked(),c.blur->isChecked(),c.opacity->value()};
    }
    return result;
}
void SettingsWidget::setQuickValues(const QuickValues &values)
{
    for(size_t app=0;app<quickAppCount;++app)for(size_t row=0;row<quickRegionCount;++row) {
        const auto &v=values[app][row];
        const auto &c=m_quick[app][row];
        c.enabled->setChecked(v.enabled);
        c.opacity->setValue(v.opacity);
        c.blur->setChecked(v.blur);
        c.blur->setEnabled(v.enabled);
    }
}

void SettingsWidget::load()
{
    QSettings prefs(configPath("Abstract/transparency.ini"), QSettings::IniFormat);
    for (int mode = 0; mode < 2; ++mode) {
        auto values = plasmaDefaults(mode);
        prefs.beginGroup(QString::fromLatin1(modes[mode]));
        for (size_t i = 0; i < keys.size(); ++i) {
            const QString key = QString::fromLatin1(keys[i]);
            values.surfaces[i].enabled = prefs.value(key + "Enabled", values.surfaces[i].enabled).toBool();
            values.surfaces[i].opacity = prefs.value(key + "Opacity", values.surfaces[i].opacity).toInt();
        }
        values.blur = prefs.value("Blur", true).toBool();
        values.blurStrength = prefs.value("BlurStrength",values.blurStrength).toInt();
        prefs.endGroup();
        setPlasmaValues(mode, values);
        m_savedPlasma[mode] = plasmaValues(mode);
    }
    QSettings decoration(configPath("abstractdecorationrc"), QSettings::IniFormat);
    decoration.beginGroup("Decoration");
    QSettings bulk(configPath("Abstract/opacity-overrides.ini"),QSettings::IniFormat);
    for(int i=0;i<2;++i) {
        const auto mode=ProfileMode(i);
        setDecorationValues(i,readTitlebarValue(decoration,mode));
        m_savedDecoration[i]=decorationValues(i);
        m_pendingDolphin[i]=m_savedDolphin[i]=readDolphinValues(mode);
        m_pendingWidgets[i]=m_savedWidgets[i]=readWidgetValues(mode);
        m_pendingQuick[i]=m_savedQuick[i]=readQuickValues(mode);
        auto values=bulkDefaults(i);
        for(size_t page=0;page<bulkPageCount;++page) {
            const int minimum=page==0 || page>=5?0:page==1?45:30;
            values[page]=std::clamp(bulk.value(profilePrefix(mode)+bulkKey(page),values[page]).toInt(),minimum,100);
        }
        m_savedBulk[i]=values;
        setBulkValues(i,values);
    }
    const QSignalBlocker block(m_profileSelector);
    m_profileSelector->setCurrentIndex(int(currentProfileMode()));
    showProfile(int(currentProfileMode()));
    m_activate->setCurrentIndex(0);
    updateChanged();
}

void SettingsWidget::stashProfile()
{
    commitEditors();
    m_pendingBulk[m_profileMode]=bulkValues(m_profileMode);
    m_pendingDolphin[m_profileMode]=dolphinValues();
    m_pendingWidgets[m_profileMode]=widgetValues();
    m_pendingQuick[m_profileMode]=quickValues();
}
void SettingsWidget::showProfile(int mode)
{
    m_profileMode=mode;
    m_plasmaPages->setCurrentIndex(mode);
    m_decorationPages->setCurrentIndex(mode);
    setBulkValues(mode,m_pendingBulk[mode]);
    setDolphinValues(m_pendingDolphin[mode]);
    setWidgetValues(m_pendingWidgets[mode]);
    setQuickValues(m_pendingQuick[mode]);
}
void SettingsWidget::resetProfile(int mode)
{
    const auto profile=ProfileMode(mode);
    setPlasmaValues(mode,plasmaDefaults(mode));
    setDecorationValues(mode,titlebarDefaults(profile));
    setBulkValues(mode,bulkDefaults(mode));
    m_pendingDolphin[mode]=dolphinDefaults(profile);
    m_pendingWidgets[mode]=widgetDefaults(profile);
    m_pendingQuick[mode]=quickDefaults(profile);
    if(mode==m_profileMode)showProfile(mode);
    updateChanged();
}
void SettingsWidget::defaults()
{
    resetProfile(0);
    resetProfile(1);
    m_activate->setCurrentIndex(0);
    updateChanged();
}

bool SettingsWidget::isDirty() const
{
    if(m_activate->currentIndex()!=0 || plasmaValues(0)!=m_savedPlasma[0]
       || plasmaValues(1)!=m_savedPlasma[1])return true;
    for(int i=0;i<2;++i)
        if(decorationValues(i)!=m_savedDecoration[i] || bulkValues(i)!=m_savedBulk[i]
           || (i==m_profileMode?dolphinValues():m_pendingDolphin[i])!=m_savedDolphin[i]
           || (i==m_profileMode?widgetValues():m_pendingWidgets[i])!=m_savedWidgets[i]
           || (i==m_profileMode?quickValues():m_pendingQuick[i])!=m_savedQuick[i])return true;
    return false;
}

void SettingsWidget::updateChanged() { if (m_activate) Q_EMIT changed(isDirty()); }

bool SettingsWidget::generatePlasma(int mode)
{
    const auto values = plasmaValues(mode);
    QStringList args{QString::fromLatin1(modes[mode]), "--source-root", QStringLiteral(ABSTRACT_THEME_ROOT)};
    for (size_t i = 0; i < keys.size(); ++i)
        args << ("--" + QString::fromLatin1(keys[i]))
             << QString::number(values.surfaces[i].enabled ? values.surfaces[i].opacity : 100);
    args << "--blur" << (values.blur ? "on" : "off");
    QString error;
    if (!run(QStringLiteral(ABSTRACT_HELPER), args, error)) {
        QMessageBox::critical(this, tr("Cannot generate style"), error);
        return false;
    }
    QSettings prefs(configPath("Abstract/transparency.ini"), QSettings::IniFormat);
    prefs.beginGroup(QString::fromLatin1(modes[mode]));
    for (size_t i = 0; i < keys.size(); ++i) {
        const QString key = QString::fromLatin1(keys[i]);
        prefs.setValue(key + "Enabled", values.surfaces[i].enabled);
        prefs.setValue(key + "Opacity", values.surfaces[i].opacity);
    }
    prefs.setValue("Blur", values.blur);
    prefs.setValue("BlurStrength",values.blurStrength);
    prefs.endGroup();
    prefs.sync();
    if (prefs.status() != QSettings::NoError) {
        QMessageBox::warning(this, tr("Preferences not saved"), tr("The style was generated, but its settings file could not be saved."));
        return false;
    }
    m_savedPlasma[mode] = values;
    return true;
}

bool SettingsWidget::saveDecoration(int mode)
{
    const auto values=decorationValues(mode);
    QSettings prefs(configPath("abstractdecorationrc"),QSettings::IniFormat);
    prefs.beginGroup("Decoration");
    writeTitlebarValue(prefs,ProfileMode(mode),values);
    prefs.sync();
    if(prefs.status()!=QSettings::NoError) {
        QMessageBox::critical(this,tr("Cannot save"),tr("Could not write the decoration configuration."));
        return false;
    }
    m_savedDecoration[mode]=values;
    return true;
}

bool SettingsWidget::saveSettings()
{
    stashProfile();
    const int selected = m_activate->currentIndex() - 1;
    QSettings plasmaConfig(configPath("plasmarc"), QSettings::IniFormat);
    plasmaConfig.sync();
    const QString current = plasmaConfig.value("Theme/name", "default").toString();
    int refresh = -1;
    bool ok = true;
    for (int mode = 0; mode < 2; ++mode) {
        auto compare=plasmaValues(mode);
        compare.blurStrength=m_savedPlasma[mode].blurStrength;
        if (mode == selected || compare != m_savedPlasma[mode]) {
            if (!generatePlasma(mode)) ok = false;
            else if (current == "Abstract-" + QString::fromLatin1(modes[mode]) + "-Custom")
                refresh = mode;
        } else if(plasmaValues(mode).blurStrength!=m_savedPlasma[mode].blurStrength) {
            QSettings prefs(configPath("Abstract/transparency.ini"),QSettings::IniFormat);
            prefs.setValue(QString::fromLatin1(modes[mode])+"/BlurStrength",plasmaValues(mode).blurStrength);
            prefs.sync();
            if(prefs.status()==QSettings::NoError)m_savedPlasma[mode]=plasmaValues(mode);
            else ok=false;
        }
    }
    for(int i=0;i<2;++i) {
        const auto mode=ProfileMode(i);
        if(decorationValues(i)!=m_savedDecoration[i] && !saveDecoration(i))ok=false;
        const auto overrides=bulkValues(i);
        if(overrides!=m_savedBulk[i]) {
            QSettings prefs(configPath("Abstract/opacity-overrides.ini"),QSettings::IniFormat);
            for(size_t page=0;page<bulkPageCount;++page)
                prefs.setValue(profilePrefix(mode)+bulkKey(page),overrides[page]);
            prefs.sync();
            if(prefs.status()==QSettings::NoError)m_savedBulk[i]=overrides;
            else ok=false;
        }
        if(m_pendingDolphin[i]!=m_savedDolphin[i]) {
            if(writeDolphinValues(m_pendingDolphin[i],mode))m_savedDolphin[i]=m_pendingDolphin[i];
            else ok=false;
        }
        if(m_pendingWidgets[i]!=m_savedWidgets[i]) {
            if(writeWidgetValues(m_pendingWidgets[i],mode))m_savedWidgets[i]=m_pendingWidgets[i];
            else ok=false;
        }
        if(m_pendingQuick[i]!=m_savedQuick[i]) {
            if(writeQuickValues(m_pendingQuick[i],mode))m_savedQuick[i]=m_pendingQuick[i];
            else ok=false;
        }
    }
    if(!ok)QMessageBox::warning(this,tr("Settings not fully saved"),tr("One or more changes could not be saved."));
    const int target = selected >= 0 ? selected : refresh;
    if (ok && target >= 0) {
        const QString base = "Abstract-" + QString::fromLatin1(modes[target]);
        const QString id = base + "-Custom";
        const QString command = QStandardPaths::findExecutable("plasma-apply-desktoptheme");
        QString error;
        // The CLI deliberately does nothing if the requested theme is already
        // selected. Switch to its original style first so Plasma receives a
        // real theme change, then restore the generated custom style.
        bool applied = !command.isEmpty();
        if (applied && current == id) {
            applied = run(command, {base}, error);
            if (applied) QThread::msleep(350);
        }
        if (applied) applied = run(command, {id}, error);
        if (!applied) {
            QMessageBox::warning(this, tr("Style generated"), tr("Select %1 in System Settings → Plasma Style.\n%2").arg(id, error));
            ok = false;
        } else {
            m_activate->setCurrentIndex(0);
        }
    }
    if(ok && qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains("KDE",Qt::CaseInsensitive))
        QProcess::startDetached("abstract-profile-sync",QStringList{});
    updateChanged();
    return ok;
}

// The Plasma style dialog uses this exact void slot signature.
void SettingsWidget::save() { const QSignalBlocker blocker(this); saveSettings(); }
}
