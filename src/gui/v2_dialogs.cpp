#include "gui/v2_dialogs.h"
#include "gui/win32_window_theme.h"

#include "analysis/standard_profiles.h"
#include "core/platform_path.h"
#include "report/report_writer.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSplitter>
#include <QSvgRenderer>
#include <QSyntaxHighlighter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextCharFormat>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace fpga::gui {
namespace {

QString qstr(std::string_view sv) {
    return QString::fromUtf8(sv.data(), static_cast<int>(sv.size()));
}

QString displayPath(const std::filesystem::path& path) {
#ifdef _WIN32
    return QString::fromStdWString(path.wstring());
#else
    return qstr(core::pathToUtf8(path));
#endif
}

QString cdcStatusLabel(const std::string& status) {
    if (status == "synchronized") return QStringLiteral("✓ 已2级同步");
    if (status == "gray-synchronized") return QStringLiteral("✓ Gray码同步");
    if (status == "multi-bit-skew-risk") return QStringLiteral("⚠ 多比特非格雷码总线偏斜风险");
    if (status == "synchronous-constraint") return QStringLiteral("✓ 约束同步时钟");
    if (status == "false-path") return QStringLiteral("✓ 约束伪路径");
    if (status == "comb-in-cdc") return QStringLiteral("✗ CDC前组合逻辑 (R-15-1)");
    if (status == "stage1-feedback") return QStringLiteral("✗ 一级同步反馈 (R-15-3)");
    return QStringLiteral("✗ 缺少同步器");
}

QColor cdcStatusColor(const std::string& status, bool dark) {
    if (status == "synchronized" || status == "gray-synchronized") {
        return dark ? QColor("#6ee7b7") : QColor("#15803d");
    }
    if (status == "multi-bit-skew-risk") {
        return dark ? QColor("#fbbf24") : QColor("#b45309");
    }
    if (status == "synchronous-constraint" || status == "false-path") {
        return dark ? QColor("#93c5fd") : QColor("#1d4ed8");
    }
    return dark ? QColor("#fca5a5") : QColor("#b91c1c");
}

class DiffHighlighter final : public QSyntaxHighlighter {
public:
    DiffHighlighter(QTextDocument* doc, bool dark) : QSyntaxHighlighter(doc), dark_(dark) {}
protected:
    void highlightBlock(const QString& text) override {
        QTextCharFormat fmt;
        if (text.startsWith("+++") || text.startsWith("---")) {
            fmt.setFontWeight(QFont::Bold);
            fmt.setForeground(dark_ ? QColor("#cbd5e1") : QColor("#334155"));
            setFormat(0, text.size(), fmt);
        } else if (text.startsWith("@@")) {
            fmt.setForeground(dark_ ? QColor("#7dd3fc") : QColor("#0369a1"));
            setFormat(0, text.size(), fmt);
        } else if (text.startsWith('+')) {
            fmt.setForeground(dark_ ? QColor("#86efac") : QColor("#166534"));
            fmt.setBackground(dark_ ? QColor(22, 101, 52, 60) : QColor(220, 252, 231));
            setFormat(0, text.size(), fmt);
        } else if (text.startsWith('-')) {
            fmt.setForeground(dark_ ? QColor("#fca5a5") : QColor("#991b1b"));
            fmt.setBackground(dark_ ? QColor(153, 27, 27, 60) : QColor(254, 226, 226));
            setFormat(0, text.size(), fmt);
        }
    }
private:
    bool dark_{false};
};

QString chapterLabelForRule(const std::string& standardId, std::string_view clauseId) {
    if (standardId == "GJB10157-2021") {
        const auto pub = analysis::standardRuleDisplayId(clauseId);
        const auto dash = pub.find('-', 2);
        if (dash != std::string::npos) {
            return QStringLiteral("第 %1 组规则").arg(qstr(pub.substr(2, dash - 2)));
        }
    }
    // Extract 4.X from GJB9765.4.X...
    if (clauseId.starts_with("GJB9765.4.")) {
        const auto rest = clauseId.substr(10);
        const auto dot = rest.find('.');
        const auto sec = dot == std::string_view::npos ? rest : rest.substr(0, dot);
        return QStringLiteral("GJB 9765 第 4.%1 节").arg(qstr(sec));
    }
    return QStringLiteral("其他条款");
}

} // namespace

// ============================================================================
// FsmGraphCanvas (True Vector SVG Renderer with Smooth Zoom & Pan)
// ============================================================================

FsmGraphCanvas::FsmGraphCanvas(QWidget* parent)
    : QWidget(parent), renderer_(std::make_unique<QSvgRenderer>()) {
    setObjectName("fsmGraphCanvas");
    setMinimumSize(540, 340);
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);
    setToolTip(QStringLiteral("矢量 SVG 状态转移图：滚轮无级缩放，左键拖拽平移。"));
}

FsmGraphCanvas::~FsmGraphCanvas() = default;

void FsmGraphCanvas::setFsm(const analysis::FsmDiagramSummary* fsm) {
    if (fsm) fsm_ = *fsm;
    else fsm_.reset();
    zoom_ = 1.0;
    pan_ = QPointF(0.0, 0.0);
    rebuildSvg();
}

void FsmGraphCanvas::setDark(bool dark) {
    dark_ = dark;
    rebuildSvg();
}

void FsmGraphCanvas::setShowConditions(bool show) {
    showConditions_ = show;
    rebuildSvg();
}

void FsmGraphCanvas::zoomIn() {
    zoom_ = std::clamp(zoom_ * 1.25, 0.30, 6.0);
    update();
}

void FsmGraphCanvas::zoomOut() {
    zoom_ = std::clamp(zoom_ / 1.25, 0.30, 6.0);
    update();
}

void FsmGraphCanvas::resetView() {
    zoom_ = 1.0;
    pan_ = QPointF(0.0, 0.0);
    update();
}

void FsmGraphCanvas::rebuildSvg() {
    if (fsm_) {
        svgXml_ = report::renderFsmSvg(*fsm_, dark_, showConditions_);
        renderer_->load(QByteArray(svgXml_.data(), static_cast<int>(svgXml_.size())));
    } else {
        svgXml_.clear();
        renderer_->load(QByteArray());
    }
    update();
}

bool FsmGraphCanvas::renderToPng(const QString& path, double scale) const {
    if (!renderer_ || !renderer_->isValid()) return false;
    QSize sz = renderer_->defaultSize();
    if (sz.isEmpty()) sz = QSize(1040, 660);
    const QSize outSz(static_cast<int>(std::round(sz.width() * scale)),
                      static_cast<int>(std::round(sz.height() * scale)));
    QImage img(outSz, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    renderer_->render(&p, QRectF(0, 0, outSz.width(), outSz.height()));
    p.end();
    return img.save(path, "PNG");
}

void FsmGraphCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QColor bg = dark_ ? QColor("#151820") : QColor("#fafbfe");
    const QColor border = dark_ ? QColor("#2f3646") : QColor("#d8dfec");
    const QColor mutedInk = dark_ ? QColor("#94a3b8") : QColor("#64748b");
    p.fillRect(rect(), bg);

    if (!fsm_ || fsm_->states.empty() || !renderer_ || !renderer_->isValid()) {
        p.setPen(QPen(border, 1));
        p.drawRoundedRect(rect().adjusted(1, 1, -2, -2), 8, 8);
        p.setPen(mutedInk);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("当前设计未检出可绘制的状态机"));
        return;
    }

    QSizeF vb = renderer_->defaultSize();
    if (vb.isEmpty()) vb = QSizeF(900.0, 560.0);
    const double availW = std::max(100.0, static_cast<double>(width()) - 8.0);
    const double availH = std::max(100.0, static_cast<double>(height()) - 8.0);
    const double baseScale = std::min(availW / vb.width(), availH / vb.height());
    const double drawW = vb.width() * baseScale * zoom_;
    const double drawH = vb.height() * baseScale * zoom_;
    const double left = (width() - drawW) * 0.5 + pan_.x();
    const double top = (height() - drawH) * 0.5 + pan_.y();

    p.setClipRect(rect().adjusted(2, 2, -2, -2));
    renderer_->render(&p, QRectF(left, top, drawW, drawH));

    // Zoom indicator badge at bottom-right
    p.setClipping(false);
    p.setPen(QPen(border, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(rect().adjusted(1, 1, -2, -2), 8, 8);
    QFont badgeFont = font();
    badgeFont.setPointSize(9);
    p.setFont(badgeFont);
    p.setPen(mutedInk);
    p.drawText(rect().adjusted(0, 0, -12, -8), Qt::AlignRight | Qt::AlignBottom,
               QStringLiteral("矢量 SVG · %1%").arg(qRound(zoom_ * 100.0)));
}

void FsmGraphCanvas::wheelEvent(QWheelEvent* event) {
    const double factor = event->angleDelta().y() > 0 ? 1.15 : (1.0 / 1.15);
    zoom_ = std::clamp(zoom_ * factor, 0.30, 6.0);
    update();
    event->accept();
}

void FsmGraphCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        lastMousePos_ = event->position();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void FsmGraphCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (dragging_) {
        pan_ += (event->position() - lastMousePos_);
        lastMousePos_ = event->position();
        update();
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void FsmGraphCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        setCursor(Qt::OpenHandCursor);
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

// ============================================================================
// DesignInsightsDialog
// ============================================================================

namespace {
void configureResizableTable(QTableWidget* table, const std::vector<int>& initialWidths) {
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->setShowGrid(true);
    table->setWordWrap(false);
    table->setTextElideMode(Qt::ElideRight);
    table->setFrameShape(QFrame::Box);
    table->setFrameShadow(QFrame::Plain);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    table->verticalHeader()->hide();
    table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table->verticalHeader()->setDefaultSectionSize(34);
    auto* hdr = table->horizontalHeader();
    hdr->setStretchLastSection(true);
    hdr->setMinimumSectionSize(72);
    hdr->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    hdr->setSectionResizeMode(QHeaderView::Interactive);
    hdr->setToolTip(QStringLiteral("拖动列标题分隔线可自由调节列宽，末列自动填充右侧空间"));
    for (int col = 0; col < table->columnCount() && col < static_cast<int>(initialWidths.size()); ++col) {
        table->setColumnWidth(col, initialWidths[static_cast<std::size_t>(col)]);
    }
}
} // namespace

DesignInsightsDialog::DesignInsightsDialog(const analysis::AnalysisResult& result, bool dark,
                                           JumpCallback onJump, QWidget* parent)
    : QDialog(parent), fsms_(result.fsmDiagrams) {
    setObjectName("designInsightsDialog");
    setWindowTitle(QStringLiteral("跨时钟域 (CDC) 矩阵与状态机可视化"));
    setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                   Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setAttribute(Qt::WA_DeleteOnClose);
    setMinimumSize(780, 560);
    resize(1080, 740);

    auto* layout = new QVBoxLayout(this);
    auto* tabs = new QTabWidget(this);
    tabs->setObjectName("designInsightsTabs");

    // Tab 1: CDC Matrix + Clock Domain Diagnostic Summary
    auto* cdcPage = new QWidget(tabs);
    auto* cdcLayout = new QVBoxLayout(cdcPage);

    std::set<std::string> detectedClocks;
    std::size_t unitsWithClocks = 0;
    for (const auto& unit : result.structure) {
        if (!unit.clocks.empty()) ++unitsWithClocks;
        for (const auto& clk : unit.clocks) {
            if (!clk.signal.empty()) detectedClocks.insert(clk.signal);
        }
    }
    QStringList clockNames;
    for (const auto& clk : detectedClocks) {
        clockNames.push_back(qstr(clk));
        if (clockNames.size() >= 8) break;
    }
    QString clockListText = clockNames.join(QStringLiteral(", "));
    if (detectedClocks.size() > 8) {
        clockListText += QStringLiteral(" 等 %1 个").arg(detectedClocks.size());
    }

    std::size_t safeSyncCount = 0;
    std::size_t exemptCount = 0;
    std::size_t riskCount = 0;
    for (const auto& c : result.cdcCrossings) {
        if (c.status == "synchronized" || c.status == "gray-synchronized") ++safeSyncCount;
        else if (c.status == "synchronous-constraint" || c.status == "false-path") ++exemptCount;
        else ++riskCount;
    }

    QString summaryText;
    if (!result.cdcCrossings.empty()) {
        summaryText = QStringLiteral("已识别时钟信号 %1 个（%2）· 跨时钟域交互 %3 条（✓ 安全同步 %4 · ✓ 约束豁免 %5 · ⚠ 风险 %6）。双击任意行可跳转至 RTL 源码；拖动列标题分隔线可自由调节列宽。")
            .arg(detectedClocks.size())
            .arg(clockListText.isEmpty() ? QStringLiteral("无") : clockListText)
            .arg(result.cdcCrossings.size())
            .arg(safeSyncCount).arg(exemptCount).arg(riskCount);
    } else if (detectedClocks.empty()) {
        summaryText = QStringLiteral("未检出跨时钟域交互：当前分析的 %1 个设计单元中未识别到时序时钟域（工程可能仅包含组合逻辑或声明文件）。")
            .arg(result.structure.size());
    } else if (detectedClocks.size() == 1) {
        summaryText = QStringLiteral("未检出跨时钟域交互：当前工程 %1 个含时序模块均工作于单一时钟域（%2），属于单时钟域同步设计，因此无异步跨时钟域路径。")
            .arg(unitsWithClocks).arg(clockListText);
    } else {
        summaryText = QStringLiteral("未检出直接跨时钟域信号传输：当前工程共识别到 %1 个时钟名（%2），各模块内部及已解析顶层实例连线中未发现跨时钟域信号交叉。若顶层文件或外部时钟/FIFO IP 未纳入分析，请将顶层 RTL 与 XDC/SDC 时序约束一并加入后重新分析。")
            .arg(detectedClocks.size()).arg(clockListText);
    }

    auto* cdcSummary = new QLabel(summaryText, cdcPage);
    cdcSummary->setObjectName("cdcSummaryLabel");
    cdcSummary->setWordWrap(true);
    cdcSummary->setStyleSheet(dark
        ? QStringLiteral("QLabel#cdcSummaryLabel { background: #1e2430; border: 1px solid #334155; border-radius: 6px; padding: 8px 12px; color: #cbd5e1; }")
        : QStringLiteral("QLabel#cdcSummaryLabel { background: #f1f5f9; border: 1px solid #cbd5e1; border-radius: 6px; padding: 8px 12px; color: #334155; }"));
    cdcLayout->addWidget(cdcSummary);

    cdcTable_ = new QTableWidget(static_cast<int>(result.cdcCrossings.size()), 6, cdcPage);
    cdcTable_->setObjectName("cdcMatrixTable");
    cdcTable_->setHorizontalHeaderLabels({QStringLiteral("模块"), QStringLiteral("源时钟"),
        QStringLiteral("目标时钟"), QStringLiteral("跨时钟域信号"), QStringLiteral("同步状态"),
        QStringLiteral("位置")});
    for (int i = 0; i < static_cast<int>(result.cdcCrossings.size()); ++i) {
        const auto& c = result.cdcCrossings[static_cast<std::size_t>(i)];
        auto* modItem = new QTableWidgetItem(qstr(c.moduleName));
        modItem->setToolTip(qstr(c.moduleName));
        cdcTable_->setItem(i, 0, modItem);
        cdcTable_->setItem(i, 1, new QTableWidgetItem(qstr(c.sourceClock)));
        cdcTable_->setItem(i, 2, new QTableWidgetItem(qstr(c.destinationClock)));
        auto* sigItem = new QTableWidgetItem(qstr(c.signalName));
        sigItem->setToolTip(qstr(c.signalName));
        cdcTable_->setItem(i, 3, sigItem);
        auto* statusItem = new QTableWidgetItem(cdcStatusLabel(c.status));
        statusItem->setForeground(cdcStatusColor(c.status, dark));
        statusItem->setToolTip(cdcStatusLabel(c.status));
        cdcTable_->setItem(i, 4, statusItem);
        const auto fileStr = displayPath(c.location.file);
        auto* locItem = new QTableWidgetItem(
            QStringLiteral("%1:%2").arg(QFileInfo(fileStr).fileName()).arg(c.location.line));
        locItem->setToolTip(QStringLiteral("%1:%2").arg(fileStr).arg(c.location.line));
        locItem->setData(Qt::UserRole, fileStr);
        locItem->setData(Qt::UserRole + 1, static_cast<int>(c.location.line));
        cdcTable_->setItem(i, 5, locItem);
    }
    configureResizableTable(cdcTable_, {160, 120, 120, 160, 220, 200});
    cdcTable_->setSortingEnabled(true);
    connect(cdcTable_, &QTableWidget::cellDoubleClicked, this, [this, onJump](int row, int) {
        if (!onJump) return;
        if (const auto* loc = cdcTable_->item(row, 5)) {
            onJump(loc->data(Qt::UserRole).toString(), loc->data(Qt::UserRole + 1).toInt());
        }
    });
    cdcLayout->addWidget(cdcTable_, 1);
    tabs->addTab(cdcPage, QStringLiteral("CDC 交互矩阵 (%1)").arg(result.cdcCrossings.size()));

    // Tab 2: FSM State Graph (True Vector SVG + Zoom/Pan + Transition Conditions Table)
    auto* fsmPage = new QWidget(tabs);
    auto* fsmLayout = new QVBoxLayout(fsmPage);
    auto* fsmTop = new QHBoxLayout;
    fsmTop->addWidget(new QLabel(QStringLiteral("选择状态机："), fsmPage));
    fsmSelector_ = new QComboBox(fsmPage);
    fsmSelector_->setObjectName("fsmSelectorCombo");
    for (const auto& f : fsms_) {
        fsmSelector_->addItem(QStringLiteral("%1 :: %2 (%3 态)")
            .arg(qstr(f.moduleName), qstr(f.stateSignal)).arg(f.states.size()));
    }
    fsmTop->addWidget(fsmSelector_, 1);
    auto* showCondCheck = new QCheckBox(QStringLiteral("显示转移条件"), fsmPage);
    showCondCheck->setObjectName("fsmShowConditionsCheck");
    showCondCheck->setChecked(true);
    fsmTop->addWidget(showCondCheck);
    auto* zoomInBtn = new QPushButton(QStringLiteral("放大 +"), fsmPage);
    zoomInBtn->setObjectName("fsmZoomInButton");
    auto* zoomOutBtn = new QPushButton(QStringLiteral("缩小 -"), fsmPage);
    zoomOutBtn->setObjectName("fsmZoomOutButton");
    auto* resetZoomBtn = new QPushButton(QStringLiteral("100%"), fsmPage);
    resetZoomBtn->setObjectName("fsmResetZoomButton");
    auto* layoutToggleBtn = new QPushButton(QStringLiteral("左右分栏"), fsmPage);
    layoutToggleBtn->setObjectName("fsmLayoutToggleButton");
    layoutToggleBtn->setToolTip(QStringLiteral("在“上下分栏”与“左右分栏”之间切换，可自由拖动中间分隔条调节宽度或高度"));
    auto* exportSvgBtn = new QPushButton(QStringLiteral("导出 SVG…"), fsmPage);
    exportSvgBtn->setObjectName("exportFsmSvgButton");
    exportSvgBtn->setEnabled(!fsms_.empty());
    auto* exportPngBtn = new QPushButton(QStringLiteral("导出 PNG…"), fsmPage);
    exportPngBtn->setObjectName("exportFsmPngButton");
    exportPngBtn->setEnabled(!fsms_.empty());
    fsmTop->addWidget(zoomInBtn);
    fsmTop->addWidget(zoomOutBtn);
    fsmTop->addWidget(resetZoomBtn);
    fsmTop->addWidget(layoutToggleBtn);
    fsmTop->addWidget(exportSvgBtn);
    fsmTop->addWidget(exportPngBtn);
    fsmLayout->addLayout(fsmTop);

    fsmSummaryLabel_ = new QLabel(fsmPage);
    fsmSummaryLabel_->setWordWrap(true);
    fsmLayout->addWidget(fsmSummaryLabel_);

    auto* fsmSplitter = new QSplitter(Qt::Vertical, fsmPage);
    fsmSplitter->setObjectName("fsmContentSplitter");
    fsmSplitter->setHandleWidth(7);
    fsmSplitter->setChildrenCollapsible(false);
    fsmCanvas_ = new FsmGraphCanvas(fsmSplitter);
    fsmCanvas_->setDark(dark);
    fsmCanvas_->setMinimumSize(360, 240);
    fsmSplitter->addWidget(fsmCanvas_);

    auto* tableBox = new QWidget(fsmSplitter);
    auto* tableBoxLayout = new QVBoxLayout(tableBox);
    tableBoxLayout->setContentsMargins(0, 4, 0, 0);
    tableBoxLayout->setSpacing(4);
    auto* tableHint = new QLabel(
        QStringLiteral("状态转移条件明细（拖动列标题分隔线可自由调节左右列宽，拖动上方/中间分隔条可调节画布与表格比例）"),
        tableBox);
    tableHint->setObjectName("caption");
    tableBoxLayout->addWidget(tableHint);

    fsmTransitionsTable_ = new QTableWidget(0, 4, tableBox);
    fsmTransitionsTable_->setObjectName("fsmTransitionsTable");
    fsmTransitionsTable_->setHorizontalHeaderLabels({
        QStringLiteral("源状态"), QStringLiteral("目标状态"),
        QStringLiteral("转移条件"), QStringLiteral("位翻转 (ΔH)")});
    configureResizableTable(fsmTransitionsTable_, {155, 155, 520, 110});
    fsmTransitionsTable_->setSortingEnabled(true);
    tableBoxLayout->addWidget(fsmTransitionsTable_, 1);
    tableBox->setMinimumSize(280, 140);
    fsmSplitter->addWidget(tableBox);
    fsmSplitter->setStretchFactor(0, 3);
    fsmSplitter->setStretchFactor(1, 2);
    fsmSplitter->setSizes({420, 200});
    fsmLayout->addWidget(fsmSplitter, 1);

    connect(layoutToggleBtn, &QPushButton::clicked, this, [fsmSplitter, layoutToggleBtn] {
        const bool toHorizontal = (fsmSplitter->orientation() == Qt::Vertical);
        fsmSplitter->setOrientation(toHorizontal ? Qt::Horizontal : Qt::Vertical);
        layoutToggleBtn->setText(toHorizontal ? QStringLiteral("上下分栏") : QStringLiteral("左右分栏"));
        fsmSplitter->setSizes(toHorizontal ? QList<int>{620, 420} : QList<int>{420, 200});
    });

    connect(showCondCheck, &QCheckBox::toggled, fsmCanvas_, &FsmGraphCanvas::setShowConditions);
    connect(zoomInBtn, &QPushButton::clicked, fsmCanvas_, &FsmGraphCanvas::zoomIn);
    connect(zoomOutBtn, &QPushButton::clicked, fsmCanvas_, &FsmGraphCanvas::zoomOut);
    connect(resetZoomBtn, &QPushButton::clicked, fsmCanvas_, &FsmGraphCanvas::resetView);
    connect(exportSvgBtn, &QPushButton::clicked, this, [this] {
        const int idx = fsmSelector_->currentIndex();
        if (idx < 0 || static_cast<std::size_t>(idx) >= fsms_.size()) return;
        const auto& fsm = fsms_[static_cast<std::size_t>(idx)];
        const auto path = QFileDialog::getSaveFileName(this, QStringLiteral("导出 FSM 状态转移图 (SVG)"),
            QStringLiteral("%1_%2.svg").arg(qstr(fsm.moduleName), qstr(fsm.stateSignal)),
            QStringLiteral("SVG 矢量图 (*.svg)"));
        if (path.isEmpty()) return;
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return;
        const auto& svg = fsmCanvas_->svgXml();
        file.write(svg.data(), static_cast<qint64>(svg.size()));
        file.commit();
    });
    connect(exportPngBtn, &QPushButton::clicked, this, [this] {
        const int idx = fsmSelector_->currentIndex();
        if (idx < 0 || static_cast<std::size_t>(idx) >= fsms_.size()) return;
        const auto& fsm = fsms_[static_cast<std::size_t>(idx)];
        const auto path = QFileDialog::getSaveFileName(this, QStringLiteral("导出 FSM 状态转移图 (PNG)"),
            QStringLiteral("%1_%2.png").arg(qstr(fsm.moduleName), qstr(fsm.stateSignal)),
            QStringLiteral("PNG 图片 (*.png)"));
        if (path.isEmpty()) return;
        if (!fsmCanvas_->renderToPng(path, 2.0)) {
            fsmCanvas_->grab().save(path, "PNG");
        }
    });

    connect(fsmSelector_, &QComboBox::currentIndexChanged, this, &DesignInsightsDialog::selectFsm);
    if (!fsms_.empty()) selectFsm(0);
    else fsmSummaryLabel_->setText(QStringLiteral("当前分析结果中未识别到状态机。"));
    tabs->addTab(fsmPage, QStringLiteral("FSM 状态转移图 (%1)").arg(fsms_.size()));

    // Tab 3: Clock & Reset Topology (from DesignDatabase)
    auto* topoPage = new QWidget(tabs);
    auto* topoLayout = new QVBoxLayout(topoPage);
    auto* topoTree = new QTreeWidget(topoPage);
    topoTree->setObjectName("clockResetTopologyTree");
    topoTree->setHeaderLabels({QStringLiteral("模块 / 域对象"), QStringLiteral("属性"), QStringLiteral("统计")});
    const auto db = analysis::Analyzer::buildDesignDatabase(result);
    const auto mods = db.getModules();
    for (const auto& modRef : mods) {
        const auto& mod = modRef.get();
        auto* modItem = new QTreeWidgetItem(topoTree, {
            qstr(mod.name()),
            QStringLiteral("设计模块"),
            QStringLiteral("端口 %1 / 时钟 %2 / 复位 %3 / 实例 %4")
                .arg(mod.ports().size()).arg(mod.clocks().size())
                .arg(mod.resets().size()).arg(mod.instances().size())});
        for (const auto& clk : mod.clocks()) {
            new QTreeWidgetItem(modItem, {QStringLiteral("时钟: %1").arg(qstr(clk.name)),
                QStringLiteral("Clock Domain"), QStringLiteral("Line %1").arg(clk.location.line)});
        }
        for (const auto& rst : mod.resets()) {
            new QTreeWidgetItem(modItem, {QStringLiteral("复位: %1").arg(qstr(rst.name)),
                QStringLiteral("%1 / %2")
                    .arg(rst.asynchronous ? QStringLiteral("异步") : QStringLiteral("同步"))
                    .arg(rst.activeHigh ? QStringLiteral("高有效") : QStringLiteral("低有效")),
                QStringLiteral("Line %1").arg(rst.location.line)});
        }
        modItem->setExpanded(true);
    }
    topoTree->header()->setSectionResizeMode(QHeaderView::Interactive);
    topoTree->header()->setStretchLastSection(true);
    topoTree->setColumnWidth(0, 280);
    topoTree->setColumnWidth(1, 160);
    topoTree->setColumnWidth(2, 420);
    topoLayout->addWidget(topoTree, 1);
    tabs->addTab(topoPage, QStringLiteral("时钟与复位拓扑 (%1)").arg(mods.size()));

    // Tab 4: Module Complexity Heatmap & Hierarchy SVG Export
    auto* metricsPage = new QWidget(tabs);
    auto* metricsLayout = new QVBoxLayout(metricsPage);
    auto* metricsTop = new QHBoxLayout;
    const auto qg = analysis::computeQualityGateSummary(result);
    auto* qgLabel = new QLabel(
        QStringLiteral("质量门禁评级：%1 级 · 强制条款通过率 %2% · 缺陷密度 %3 / 千行代码（双击模块跳源码）")
            .arg(QChar(qg.grade))
            .arg(qg.mandatoryPassRate, 0, 'f', 1)
            .arg(qg.densityPerKloc, 0, 'f', 1),
        metricsPage);
    qgLabel->setWordWrap(true);
    metricsTop->addWidget(qgLabel, 1);
    auto* exportHierBtn = new QPushButton(QStringLiteral("导出层次拓扑 (SVG)…"), metricsPage);
    exportHierBtn->setObjectName("exportHierarchySvgButton");
    metricsTop->addWidget(exportHierBtn);
    metricsLayout->addLayout(metricsTop);

    auto* metricsTable = new QTableWidget(static_cast<int>(result.moduleMetrics.size()), 9, metricsPage);
    metricsTable->setObjectName("moduleMetricsTable");
    metricsTable->setHorizontalHeaderLabels({QStringLiteral("模块"), QStringLiteral("寄存器"),
        QStringLiteral("组合赋值"), QStringLiteral("时钟域"), QStringLiteral("复位域"),
        QStringLiteral("子实例"), QStringLiteral("FSM"), QStringLiteral("最大分支深度"),
        QStringLiteral("CDC 风险")});
    metricsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    metricsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    metricsTable->setSortingEnabled(false);
    metricsTable->verticalHeader()->hide();
    for (int i = 0; i < static_cast<int>(result.moduleMetrics.size()); ++i) {
        const auto& m = result.moduleMetrics[static_cast<std::size_t>(i)];
        auto* nameItem = new QTableWidgetItem(qstr(m.moduleName));
        nameItem->setData(Qt::UserRole, displayPath(m.location.file));
        nameItem->setData(Qt::UserRole + 1, static_cast<int>(m.location.line));
        metricsTable->setItem(i, 0, nameItem);
        const auto numItem = [](std::size_t v) {
            auto* it = new QTableWidgetItem;
            it->setData(Qt::DisplayRole, static_cast<qulonglong>(v));
            return it;
        };
        metricsTable->setItem(i, 1, numItem(m.registerCount));
        metricsTable->setItem(i, 2, numItem(m.combAssignCount));
        metricsTable->setItem(i, 3, numItem(m.clockCount));
        metricsTable->setItem(i, 4, numItem(m.resetCount));
        metricsTable->setItem(i, 5, numItem(m.instanceCount));
        metricsTable->setItem(i, 6, numItem(m.fsmCount));
        auto* depthItem = numItem(m.maxBranchDepth);
        if (m.maxBranchDepth >= 5) depthItem->setForeground(dark ? QColor("#fca5a5") : QColor("#b91c1c"));
        else if (m.maxBranchDepth >= 4) depthItem->setForeground(dark ? QColor("#fbbf24") : QColor("#b45309"));
        metricsTable->setItem(i, 7, depthItem);
        auto* cdcItem = numItem(m.cdcRiskCount);
        if (m.cdcRiskCount > 0) cdcItem->setForeground(dark ? QColor("#fca5a5") : QColor("#b91c1c"));
        metricsTable->setItem(i, 8, cdcItem);
    }
    metricsTable->setSortingEnabled(true);
    configureResizableTable(metricsTable, {200, 88, 96, 88, 88, 88, 76, 120, 96});
    connect(metricsTable, &QTableWidget::cellDoubleClicked, this, [metricsTable, onJump](int row, int) {
        if (!onJump) return;
        if (const auto* cell = metricsTable->item(row, 0)) {
            onJump(cell->data(Qt::UserRole).toString(), cell->data(Qt::UserRole + 1).toInt());
        }
    });
    const auto hierarchySvg = report::renderHierarchySvg(result, dark);
    connect(exportHierBtn, &QPushButton::clicked, this, [this, hierarchySvg] {
        const auto path = QFileDialog::getSaveFileName(this, QStringLiteral("导出设计层次拓扑图 (SVG)"),
            QStringLiteral("design_hierarchy.svg"), QStringLiteral("SVG 矢量图 (*.svg)"));
        if (path.isEmpty()) return;
        QSaveFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            f.write(hierarchySvg.data(), static_cast<qint64>(hierarchySvg.size()));
            f.commit();
        }
    });
    metricsLayout->addWidget(metricsTable, 1);
    tabs->addTab(metricsPage, QStringLiteral("复杂度与层次 (%1)").arg(result.moduleMetrics.size()));

    layout->addWidget(tabs, 1);
    auto* footer = new QHBoxLayout;
    footer->addStretch();
    auto* closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(closeBtn);
    layout->addLayout(footer);
    applyNativeWindowTheme(this, dark);
}

void DesignInsightsDialog::selectFsm(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= fsms_.size()) {
        fsmCanvas_->setFsm(nullptr);
        if (fsmTransitionsTable_) fsmTransitionsTable_->setRowCount(0);
        return;
    }
    const auto& f = fsms_[static_cast<std::size_t>(index)];
    fsmCanvas_->setFsm(&f);
    QStringList unreachList, deadList;
    for (const auto& s : f.unreachableStates) unreachList.push_back(qstr(s));
    for (const auto& s : f.deadlockStates) deadList.push_back(qstr(s));
    fsmSummaryLabel_->setText(
        QStringLiteral("模块 %1 · 状态寄存器 %2 · 状态数 %3 · 转移边 %4 · 安全属性：%5 · 不可达态：%6 · 死锁态：%7")
            .arg(qstr(f.moduleName), qstr(f.stateSignal))
            .arg(f.states.size()).arg(f.transitions.size())
            .arg(f.hasSafeAttribute ? QStringLiteral("已声明") : QStringLiteral("未声明"))
            .arg(unreachList.isEmpty() ? QStringLiteral("无") : unreachList.join(", "))
            .arg(deadList.isEmpty() ? QStringLiteral("无") : deadList.join(", ")));
    if (fsmTransitionsTable_) {
        fsmTransitionsTable_->setSortingEnabled(false);
        fsmTransitionsTable_->setRowCount(static_cast<int>(f.transitions.size()));
        for (int i = 0; i < static_cast<int>(f.transitions.size()); ++i) {
            const auto& tr = f.transitions[static_cast<std::size_t>(i)];
            fsmTransitionsTable_->setItem(i, 0, new QTableWidgetItem(qstr(tr.fromState)));
            fsmTransitionsTable_->setItem(i, 1, new QTableWidgetItem(qstr(tr.toState)));
            const QString condText = tr.condition.empty()
                ? QStringLiteral("无条件转移 (always)")
                : qstr(tr.condition);
            auto* condItem = new QTableWidgetItem(condText);
            condItem->setToolTip(condText);
            fsmTransitionsTable_->setItem(i, 2, condItem);
            auto* hItem = new QTableWidgetItem(QStringLiteral("ΔH=%1").arg(tr.hammingDistance));
            if (tr.hammingDistance > 1) hItem->setForeground(QColor("#d97706"));
            fsmTransitionsTable_->setItem(i, 3, hItem);
        }
        fsmTransitionsTable_->setSortingEnabled(true);
    }
}

// ============================================================================
// RuleTreeDialog
// ============================================================================

RuleTreeDialog::RuleTreeDialog(const QString& standardId,
                               const QStringList& currentlyDisabled,
                               bool mandatoryOnly,
                               QWidget* parent)
    : QDialog(parent), standardId_(standardId) {
    setObjectName("ruleTreeDialog");
    setWindowTitle(QStringLiteral("可视化规则树配置 — %1").arg(standardId));
    resize(780, 580);

    auto* layout = new QVBoxLayout(this);
    auto* topRow = new QHBoxLayout;
    searchEdit_ = new QLineEdit(this);
    searchEdit_->setObjectName("ruleTreeSearch");
    searchEdit_->setPlaceholderText(QStringLiteral("搜索规则编号或关键字（如 R-15-1、时钟、状态机）…"));
    searchEdit_->setClearButtonEnabled(true);
    topRow->addWidget(searchEdit_, 1);

    mandatoryCheck_ = new QCheckBox(QStringLiteral("仅强制 R 类门禁 (--mandatory-only)"), this);
    mandatoryCheck_->setObjectName("ruleTreeMandatoryCheck");
    mandatoryCheck_->setChecked(mandatoryOnly);
    topRow->addWidget(mandatoryCheck_);
    layout->addLayout(topRow);

    auto* quickRow = new QHBoxLayout;
    auto* selectAllBtn = new QPushButton(QStringLiteral("全部启用"), this);
    auto* onlyCompulsoryBtn = new QPushButton(QStringLiteral("仅勾选强制 (R)"), this);
    auto* exportBtn = new QPushButton(QStringLiteral("导出为 .fpga-lint.conf 模板…"), this);
    quickRow->addWidget(selectAllBtn);
    quickRow->addWidget(onlyCompulsoryBtn);
    quickRow->addStretch();
    quickRow->addWidget(exportBtn);
    layout->addLayout(quickRow);

    ruleTree_ = new QTreeWidget(this);
    ruleTree_->setObjectName("ruleTreeWidget");
    ruleTree_->setHeaderLabels({QStringLiteral("规则编号"), QStringLiteral("类别"),
                                QStringLiteral("判定方式"), QStringLiteral("规则摘要")});
    std::set<QString> disabledSet;
    for (const auto& d : currentlyDisabled) disabledSet.insert(d.trimmed().toLower());

    std::map<QString, QTreeWidgetItem*> chapters;
    const std::string stdStr = standardId.toStdString();
    for (const auto& entry : analysis::standardRuleInventory()) {
        if (entry.standardId != stdStr) continue;
        const auto pubId = qstr(analysis::standardRuleDisplayId(entry.clauseId));
        const auto detail = analysis::findStandardRuleDetail(entry.clauseId);
        const QString chapter = chapterLabelForRule(stdStr, entry.clauseId);
        auto*& parentItem = chapters[chapter];
        if (!parentItem) {
            parentItem = new QTreeWidgetItem(ruleTree_, {chapter});
            parentItem->setExpanded(true);
        }
        auto* item = new QTreeWidgetItem(parentItem, {
            pubId,
            entry.compulsory ? QStringLiteral("强制 (R)") : QStringLiteral("建议 (A)"),
            detail ? qstr(analysis::standardAssessmentModeName(detail->assessmentMode)) : QString(),
            detail ? qstr(detail->summary) : QString()
        });
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        const bool isDisabled = disabledSet.contains("all") ||
            disabledSet.contains(pubId.toLower()) ||
            disabledSet.contains(qstr(entry.clauseId).toLower());
        item->setCheckState(0, isDisabled ? Qt::Unchecked : Qt::Checked);
        item->setData(0, Qt::UserRole, pubId);
        item->setData(0, Qt::UserRole + 1, entry.compulsory);
    }
    ruleTree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    ruleTree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    ruleTree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    layout->addWidget(ruleTree_, 1);

    connect(searchEdit_, &QLineEdit::textChanged, this, &RuleTreeDialog::filterTree);
    connect(selectAllBtn, &QPushButton::clicked, this, [this] {
        for (int i = 0; i < ruleTree_->topLevelItemCount(); ++i) {
            auto* grp = ruleTree_->topLevelItem(i);
            for (int j = 0; j < grp->childCount(); ++j) grp->child(j)->setCheckState(0, Qt::Checked);
        }
    });
    connect(onlyCompulsoryBtn, &QPushButton::clicked, this, [this] {
        for (int i = 0; i < ruleTree_->topLevelItemCount(); ++i) {
            auto* grp = ruleTree_->topLevelItem(i);
            for (int j = 0; j < grp->childCount(); ++j) {
                auto* ch = grp->child(j);
                ch->setCheckState(0, ch->data(0, Qt::UserRole + 1).toBool() ? Qt::Checked : Qt::Unchecked);
            }
        }
    });
    connect(exportBtn, &QPushButton::clicked, this, &RuleTreeDialog::exportTemplate);

    auto* btnRow = new QHBoxLayout;
    btnRow->addStretch();
    auto* cancelBtn = new QPushButton(QStringLiteral("取消"), this);
    auto* applyBtn = new QPushButton(QStringLiteral("应用配置"), this);
    applyBtn->setObjectName("primary");
    applyBtn->setDefault(true);
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(applyBtn);
    layout->addLayout(btnRow);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(applyBtn, &QPushButton::clicked, this, &QDialog::accept);
    applyNativeWindowTheme(this, parent && parent->palette().color(QPalette::Window).lightness() < 128);
}

void RuleTreeDialog::filterTree(const QString& query) {
    const QString needle = query.trimmed().toLower();
    for (int i = 0; i < ruleTree_->topLevelItemCount(); ++i) {
        auto* grp = ruleTree_->topLevelItem(i);
        bool anyVisible = false;
        for (int j = 0; j < grp->childCount(); ++j) {
            auto* ch = grp->child(j);
            const bool match = needle.isEmpty() ||
                ch->text(0).toLower().contains(needle) ||
                ch->text(1).toLower().contains(needle) ||
                ch->text(3).toLower().contains(needle);
            ch->setHidden(!match);
            if (match) anyVisible = true;
        }
        grp->setHidden(!anyVisible);
    }
}

QStringList RuleTreeDialog::disabledRules() const {
    QStringList out;
    for (int i = 0; i < ruleTree_->topLevelItemCount(); ++i) {
        auto* grp = ruleTree_->topLevelItem(i);
        for (int j = 0; j < grp->childCount(); ++j) {
            auto* ch = grp->child(j);
            if (ch->checkState(0) == Qt::Unchecked) {
                out.push_back(ch->data(0, Qt::UserRole).toString());
            }
        }
    }
    return out;
}

bool RuleTreeDialog::mandatoryOnly() const {
    return mandatoryCheck_->isChecked();
}

void RuleTreeDialog::exportTemplate() {
    const auto path = QFileDialog::getSaveFileName(this, QStringLiteral("导出规则配置模板"),
        QStringLiteral(".fpga-lint.conf"), QStringLiteral("配置文件 (*.conf);;所有文件 (*)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法写入：%1").arg(path));
        return;
    }
    QString content;
    content += QStringLiteral("# FPGA HDL Static Analyzer v2.0 规则模板\n");
    content += QStringLiteral("standard %1\n").arg(standardId_ == "GJB9765-2020" ? "gjb9765" : "gjb10157");
    if (mandatoryOnly()) content += QStringLiteral("mandatory-only true\n");
    for (const auto& d : disabledRules()) content += QStringLiteral("disable %1\n").arg(d);
    file.write(content.toUtf8());
    file.commit();
}

// ============================================================================
// WaiverDialog
// ============================================================================

WaiverDialog::WaiverDialog(const analysis::Violation& violation, QWidget* parent)
    : QDialog(parent), violation_(violation) {
    setObjectName("waiverDialog");
    setWindowTitle(QStringLiteral("添加结构化豁免审批记录"));
    setMinimumWidth(480);

    auto* layout = new QVBoxLayout(this);
    auto* summary = new QLabel(QStringLiteral("规则：%1\n文件：%2:%3\n问题：%4")
        .arg(qstr(analysis::standardRuleDisplayId(violation.ruleId)),
             displayPath(violation.file.filename()))
        .arg(violation.line)
        .arg(qstr(violation.message)), this);
    summary->setWordWrap(true);
    layout->addWidget(summary);

    auto* form = new QFormLayout;
    reasonEdit_ = new QLineEdit(this);
    reasonEdit_->setObjectName("waiverReasonEdit");
    reasonEdit_->setPlaceholderText(QStringLiteral("请填写技术豁免依据（如：硬件固定单周期握手已做静态时序确认）"));
    authorEdit_ = new QLineEdit(this);
    authorEdit_->setObjectName("waiverAuthorEdit");
    authorEdit_->setPlaceholderText(QStringLiteral("申请人姓名或工号"));
    approverEdit_ = new QLineEdit(this);
    approverEdit_->setObjectName("waiverApproverEdit");
    approverEdit_->setPlaceholderText(QStringLiteral("质量/评审审批人"));
    dateEdit_ = new QLineEdit(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")), this);
    dateEdit_->setObjectName("waiverDateEdit");
    form->addRow(QStringLiteral("豁免理由 *："), reasonEdit_);
    form->addRow(QStringLiteral("申请人："), authorEdit_);
    form->addRow(QStringLiteral("审批人："), approverEdit_);
    form->addRow(QStringLiteral("日期："), dateEdit_);
    layout->addLayout(form);

    auto* btns = new QHBoxLayout;
    btns->addStretch();
    auto* cancel = new QPushButton(QStringLiteral("取消"), this);
    auto* ok = new QPushButton(QStringLiteral("保存豁免"), this);
    ok->setObjectName("primary");
    ok->setDefault(true);
    btns->addWidget(cancel);
    btns->addWidget(ok);
    layout->addLayout(btns);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, [this] {
        if (reasonEdit_->text().trimmed().isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("缺少豁免理由"),
                QStringLiteral("请填写清晰的豁免理由，以便在军标评审报告中追溯。"));
            return;
        }
        accept();
    });
    applyNativeWindowTheme(this, parent && parent->palette().color(QPalette::Window).lightness() < 128);
}

std::optional<analysis::StructuredWaiver> WaiverDialog::waiver() const {
    if (result() != QDialog::Accepted) return std::nullopt;
    analysis::StructuredWaiver w;
    w.ruleId = analysis::standardRuleDisplayId(violation_.ruleId);
    w.filePattern = core::pathToGenericUtf8(violation_.file.filename());
    w.line = violation_.line;
    if (violation_.signal) w.signal = *violation_.signal;
    w.reason = reasonEdit_->text().trimmed().toStdString();
    w.author = authorEdit_->text().trimmed().toStdString();
    w.approver = approverEdit_->text().trimmed().toStdString();
    w.createdAt = dateEdit_->text().trimmed().toStdString();
    return w;
}

// ============================================================================
// AutoFixDialog
// ============================================================================

AutoFixDialog::AutoFixDialog(analysis::AutoFixPlan plan, bool dark, QWidget* parent)
    : QDialog(parent), plan_(std::move(plan)) {
    setObjectName("autoFixDialog");
    setWindowTitle(QStringLiteral("安全自动修复预览 (Unified Diff)"));
    resize(840, 560);

    auto* layout = new QVBoxLayout(this);
    auto* header = new QLabel(plan_.patches.empty()
        ? QStringLiteral("当前分析结果中没有可安全自动修复的问题。")
        : QStringLiteral("共检测到 %1 个文件、%2 处语义无风险修复项（尾随空格、VHDL 缩进、缺省分支骨架、文件头模板）。请核对下方 Diff 后再应用：")
              .arg(plan_.patches.size()).arg(plan_.totalEdits), this);
    header->setWordWrap(true);
    layout->addWidget(header);

    auto* diffView = new QPlainTextEdit(this);
    diffView->setObjectName("autoFixDiffView");
    diffView->setReadOnly(true);
    diffView->setLineWrapMode(QPlainTextEdit::NoWrap);
    diffView->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    new DiffHighlighter(diffView->document(), dark);
    std::string combinedDiff;
    for (const auto& patch : plan_.patches) combinedDiff += patch.unifiedDiff;
    diffView->setPlainText(combinedDiff.empty()
        ? QStringLiteral("（无变更）")
        : qstr(combinedDiff));
    layout->addWidget(diffView, 1);

    auto* btns = new QHBoxLayout;
    btns->addStretch();
    auto* closeBtn = new QPushButton(QStringLiteral("取消"), this);
    auto* applyBtn = new QPushButton(QStringLiteral("应用修复并重新分析"), this);
    applyBtn->setObjectName("primary");
    applyBtn->setEnabled(!plan_.patches.empty());
    btns->addWidget(closeBtn);
    btns->addWidget(applyBtn);
    layout->addLayout(btns);

    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(applyBtn, &QPushButton::clicked, this, [this] {
        std::vector<std::string> errs;
        if (!analysis::applyAutoFixPlan(plan_, errs)) {
            QStringList msgs;
            for (const auto& e : errs) msgs.push_back(qstr(e));
            QMessageBox::critical(this, QStringLiteral("应用修复失败"), msgs.join('\n'));
            return;
        }
        applied_ = true;
        accept();
    });
    applyNativeWindowTheme(this, dark);
}

// ============================================================================
// ReportCompareDialog
// ============================================================================

ReportCompareDialog::ReportCompareDialog(const analysis::ReportComparison& comparison,
                                         JumpCallback onJump, QWidget* parent)
    : QDialog(parent) {
    setObjectName("reportCompareDialog");
    setWindowTitle(QStringLiteral("历史报告回归对比"));
    setAttribute(Qt::WA_DeleteOnClose);
    resize(860, 560);

    auto* layout = new QVBoxLayout(this);
    auto* summary = new QLabel(
        QStringLiteral("对比基线：%1  |  新增回归：+%2  |  已修复：-%3  |  存量未变：%4（双击新增项跳转源码）")
            .arg(displayPath(comparison.baselineReportPath.filename()))
            .arg(comparison.added.size())
            .arg(comparison.fixed.size())
            .arg(comparison.unchangedCount),
        this);
    summary->setWordWrap(true);
    layout->addWidget(summary);

    auto* tabs = new QTabWidget(this);

    auto* addedTable = new QTableWidget(static_cast<int>(comparison.added.size()), 4, tabs);
    addedTable->setObjectName("regressionAddedTable");
    addedTable->setHorizontalHeaderLabels({QStringLiteral("规则"), QStringLiteral("文件"),
                                           QStringLiteral("行号"), QStringLiteral("新增问题描述")});
    addedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    addedTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    addedTable->verticalHeader()->hide();
    for (int i = 0; i < static_cast<int>(comparison.added.size()); ++i) {
        const auto& v = comparison.added[static_cast<std::size_t>(i)];
        auto* ruleItem = new QTableWidgetItem(qstr(analysis::standardRuleDisplayId(v.ruleId)));
        ruleItem->setData(Qt::UserRole, displayPath(v.file));
        ruleItem->setData(Qt::UserRole + 1, static_cast<int>(v.line));
        addedTable->setItem(i, 0, ruleItem);
        addedTable->setItem(i, 1, new QTableWidgetItem(displayPath(v.file.filename())));
        addedTable->setItem(i, 2, new QTableWidgetItem(QString::number(v.line)));
        addedTable->setItem(i, 3, new QTableWidgetItem(qstr(v.message)));
    }
    addedTable->horizontalHeader()->setStretchLastSection(true);
    addedTable->resizeColumnsToContents();
    connect(addedTable, &QTableWidget::cellDoubleClicked, this, [addedTable, onJump](int row, int) {
        if (!onJump) return;
        if (const auto* cell = addedTable->item(row, 0)) {
            onJump(cell->data(Qt::UserRole).toString(), cell->data(Qt::UserRole + 1).toInt());
        }
    });
    tabs->addTab(addedTable, QStringLiteral("新增回归 (+%1)").arg(comparison.added.size()));

    auto* fixedTable = new QTableWidget(static_cast<int>(comparison.fixed.size()), 4, tabs);
    fixedTable->setObjectName("regressionFixedTable");
    fixedTable->setHorizontalHeaderLabels({QStringLiteral("规则"), QStringLiteral("文件"),
                                           QStringLiteral("行号"), QStringLiteral("已修复问题")});
    fixedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    fixedTable->verticalHeader()->hide();
    for (int i = 0; i < static_cast<int>(comparison.fixed.size()); ++i) {
        const auto& f = comparison.fixed[static_cast<std::size_t>(i)];
        fixedTable->setItem(i, 0, new QTableWidgetItem(qstr(f.ruleId)));
        fixedTable->setItem(i, 1, new QTableWidgetItem(
            displayPath(core::pathFromUtf8(f.file).filename())));
        fixedTable->setItem(i, 2, new QTableWidgetItem(QString::number(f.line)));
        fixedTable->setItem(i, 3, new QTableWidgetItem(qstr(f.message)));
    }
    fixedTable->horizontalHeader()->setStretchLastSection(true);
    fixedTable->resizeColumnsToContents();
    tabs->addTab(fixedTable, QStringLiteral("已修复 (-%1)").arg(comparison.fixed.size()));

    layout->addWidget(tabs, 1);
    auto* closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    layout->addWidget(closeBtn, 0, Qt::AlignRight);
    applyNativeWindowTheme(this, parent && parent->palette().color(QPalette::Window).lightness() < 128);
}

} // namespace fpga::gui
