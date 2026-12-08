#pragma once
#include <QComboBox>
#include <QMap>
#include <QPlainTextEdit>
#include <QSyntaxHighlighter>

class QFrame;
class QMenu;
class QPushButton;
class QPaintEvent;

namespace fpga::gui {
class RuleSetComboBox final : public QComboBox {
public:
    explicit RuleSetComboBox(QWidget* parent=nullptr);
    void setDark(bool dark);
    void showPopup() override;
    void hidePopup() override;
protected:
    void mousePressEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void paintEvent(QPaintEvent*) override;
    bool eventFilter(QObject*,QEvent*) override;
private:
    bool dark_{};
    QFrame* popup_{};
    QList<QPushButton*> options_;
};
class HdlHighlighter final : public QSyntaxHighlighter {
public:
    explicit HdlHighlighter(QTextDocument* document);
    void setDark(bool dark);
protected:
    void highlightBlock(const QString&) override;
private:
    bool dark_{};
};
class SourceEditor final : public QPlainTextEdit {
public:
    explicit SourceEditor(QWidget* parent=nullptr);
    void setDark(bool dark);
    // Maps 1-based line number -> severity rank (1=Error/Critical, 2=Warning, 3=Suggestion/Info).
    void setDiagnostics(const QMap<int, int>& lineSeverities);
    [[nodiscard]] const QMap<int, int>& diagnostics() const noexcept { return diagnostics_; }
    void paintGutter(QPaintEvent*);
protected:
    void resizeEvent(QResizeEvent*) override;
private:
    int gutterWidth()const;
    void highlightLine();
    QWidget* gutter_{};
    HdlHighlighter* highlighter_{};
    QMap<int, int> diagnostics_;
    bool dark_{};
};
QString studioStyleSheet(bool dark);
void polishRoundedComboPopup(QComboBox* combo);
void polishRoundedMenuPopup(QMenu* menu);
}
