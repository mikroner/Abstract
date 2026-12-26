// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QWidget>
#include <array>
#include <vector>
#include "../common/widgetsettings.h"
#include "../common/quicksettings.h"
#include "../common/decorationsettings.h"

class QCheckBox;
class QComboBox;
class QStackedWidget;

namespace Abstract {
class PercentEdit;
class SettingsWidget final : public QWidget {
    Q_OBJECT
public:
    explicit SettingsWidget(QWidget *parent = nullptr);
    bool saveSettings();
    bool isDirty() const;
public Q_SLOTS:
    void load();
    void defaults();
    void save();
Q_SIGNALS:
    void changed(bool dirty);
private:
    struct SurfaceValue {
        bool enabled;
        int opacity;
        bool operator==(const SurfaceValue &) const = default;
    };
    struct PlasmaValues {
        std::array<SurfaceValue, 4> surfaces;
        bool blur;
        int blurStrength;
        bool operator==(const PlasmaValues &) const = default;
    };
    struct DecorationControls {
        QCheckBox *enabled=nullptr, *blur=nullptr;
        PercentEdit *opacity=nullptr;
    };
    // Two fixed panels (Plasma and decoration), plus shared profile-bound
    // client panels. Every application scope gets its own remembered override.
    static constexpr size_t bulkPageCount=5+quickAppCount;
    using BulkValues=std::array<int,bulkPageCount>;
    struct PlasmaControls {
        std::array<QCheckBox *, 4> enabled{};
        std::array<PercentEdit *, 4> opacity{};
        QCheckBox *blur = nullptr;
        PercentEdit *blurStrength = nullptr;
    };
    static PlasmaValues plasmaDefaults(int mode);
    PlasmaValues plasmaValues(int mode) const;
    void setPlasmaValues(int mode, const PlasmaValues &values);
    TitlebarValue decorationValues(int mode) const;
    void setDecorationValues(int mode,const TitlebarValue &values);
    PercentEdit *makePercentEdit(int minimum);
    QWidget *makePageTools(size_t page,int mode,int minimum,
                           const std::vector<QCheckBox *> &checks,const std::vector<PercentEdit *> &spins);
    void commitEditors();
    std::vector<PercentEdit *> m_editors;
    static BulkValues bulkDefaults(int mode);
    BulkValues bulkValues(int mode) const;
    void setBulkValues(int mode,const BulkValues &values);
    DolphinValues dolphinValues() const;
    void setDolphinValues(const DolphinValues &values);
    WidgetValues widgetValues() const;
    void setWidgetValues(const WidgetValues &values);
    void updateWidgetControls();
    QuickValues quickValues() const;
    void setQuickValues(const QuickValues &values);
    void updateChanged();
    void stashProfile();
    void showProfile(int mode);
    void resetProfile(int mode);
    bool generatePlasma(int mode);
    bool saveDecoration(int mode);
    std::array<PlasmaControls, 2> m_plasma{};
    std::array<PlasmaValues, 2> m_savedPlasma{};
    std::array<TitlebarValue,2> m_savedDecoration{};
    std::array<DecorationControls,2> m_decoration{};
    std::array<std::array<PercentEdit *,bulkPageCount>,2> m_bulk{};
    std::array<BulkValues,2> m_savedBulk{},m_pendingBulk{};
    struct DolphinControls {
        QCheckBox *enabled = nullptr, *blur = nullptr;
        PercentEdit *opacity = nullptr;
    };
    std::array<DolphinControls, DolphinSurfaceCount> m_dolphin{};
    std::array<DolphinValues,2> m_savedDolphin{}, m_pendingDolphin{};
    std::array<std::array<DolphinControls,widgetRegions.size()>,2> m_widgets{};
    std::array<WidgetValues,2> m_savedWidgets{}, m_pendingWidgets{};
    std::array<std::array<DolphinControls,quickRegionCount>,quickAppCount> m_quick{};
    std::array<QuickValues,2> m_savedQuick{}, m_pendingQuick{};
    QCheckBox *m_konsoleOverride = nullptr;
    QWidget *m_konsoleGrid = nullptr;
    QComboBox *m_activate = nullptr, *m_profileSelector = nullptr;
    int m_profileMode = 0;
    QStackedWidget *m_plasmaPages=nullptr, *m_decorationPages=nullptr;
};
}
