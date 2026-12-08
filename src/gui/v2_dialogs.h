#pragma once

#include "analysis/analyzer.h"
#include "analysis/auto_fixer.h"
#include "analysis/waiver_store.h"

#include <QDialog>
#include <QPointF>
#include <QString>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class QComboBox;
class QCheckBox;
class QLabel;
class QLineEdit;
class QMouseEvent;
class QPlainTextEdit;
class QSvgRenderer;
class QTableWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QWheelEvent;

namespace fpga::gui {

// True interactive Vector SVG renderer for FSM visualization (QSvgRenderer + zoom & drag-pan).
class FsmGraphCanvas final : public QWidget {
public:
    explicit FsmGraphCanvas(QWidget* parent = nullptr);
    ~FsmGraphCanvas() override;
    void setFsm(const analysis::FsmDiagramSummary* fsm);
    void setDark(bool dark);
    void setShowConditions(bool show);
    void zoomIn();
    void zoomOut();
    void resetView();
    [[nodiscard]] const std::string& svgXml() const noexcept { return svgXml_; }
    [[nodiscard]] bool renderToPng(const QString& path, double scale = 2.0) const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void rebuildSvg();

    std::optional<analysis::FsmDiagramSummary> fsm_;
    std::string svgXml_;
    std::unique_ptr<QSvgRenderer> renderer_;
    bool dark_{false};
    bool showConditions_{true};
    double zoom_{1.0};
    QPointF pan_{0.0, 0.0};
    bool dragging_{false};
    QPointF lastMousePos_{0.0, 0.0};
};

// Interactive Vector SVG FSM Graph + Clock/Reset Topology + Complexity dialog.
class DesignInsightsDialog final : public QDialog {
public:
    using JumpCallback = std::function<void(const QString& file, int line)>;
    DesignInsightsDialog(const analysis::AnalysisResult& result, bool dark,
                         JumpCallback onJump, QWidget* parent = nullptr);

private:
    void selectFsm(int index);

    std::vector<analysis::FsmDiagramSummary> fsms_;
    QComboBox* fsmSelector_{nullptr};
    QLabel* fsmSummaryLabel_{nullptr};
    FsmGraphCanvas* fsmCanvas_{nullptr};
    QTableWidget* fsmTransitionsTable_{nullptr};
};

// Interactive chapter-grouped rule tree configuration dialog (222 GJB rules)
// with per-rule severity overrides, fact-layer badges, code examples, and ruleset I/O.
class RuleTreeDialog final : public QDialog {
public:
    RuleTreeDialog(const QString& standardId,
                   const QStringList& currentlyDisabled,
                   bool mandatoryOnly,
                   const std::vector<analysis::RuleSeverityOverride>& currentOverrides = {},
                   QWidget* parent = nullptr);

    [[nodiscard]] QStringList disabledRules() const;
    [[nodiscard]] bool mandatoryOnly() const;
    [[nodiscard]] std::vector<analysis::RuleSeverityOverride> severityOverrides() const;

private:
    void filterTree(const QString& query);
    void updateRulePreview(QTreeWidgetItem* item);
    void importRuleset();
    void exportRuleset();
    void exportTemplate();

    QString standardId_;
    QLineEdit* searchEdit_{nullptr};
    QCheckBox* mandatoryCheck_{nullptr};
    QTreeWidget* ruleTree_{nullptr};
    QPlainTextEdit* examplePreview_{nullptr};
};

// Structured waiver creation dialog (reason, author, approver, date).
class WaiverDialog final : public QDialog {
public:
    WaiverDialog(const analysis::Violation& violation, QWidget* parent = nullptr);
    [[nodiscard]] std::optional<analysis::StructuredWaiver> waiver() const;

private:
    analysis::Violation violation_;
    QLineEdit* reasonEdit_{nullptr};
    QLineEdit* authorEdit_{nullptr};
    QLineEdit* approverEdit_{nullptr};
    QLineEdit* dateEdit_{nullptr};
};

// Safe Auto-Fix Unified Diff preview & apply dialog.
class AutoFixDialog final : public QDialog {
public:
    explicit AutoFixDialog(analysis::AutoFixPlan plan, bool dark, QWidget* parent = nullptr);
    [[nodiscard]] bool applied() const noexcept { return applied_; }

private:
    analysis::AutoFixPlan plan_;
    bool applied_{false};
};

// Historical JSON Report Regression Comparison dialog (+Added / -Fixed / =Unchanged).
class ReportCompareDialog final : public QDialog {
public:
    using JumpCallback = std::function<void(const QString& file, int line)>;
    ReportCompareDialog(const analysis::ReportComparison& comparison,
                        JumpCallback onJump, QWidget* parent = nullptr);
};

} // namespace fpga::gui
