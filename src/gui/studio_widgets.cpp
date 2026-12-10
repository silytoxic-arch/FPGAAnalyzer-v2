#include "gui/studio_widgets.h"
#include <QAbstractItemView>
#include <QApplication>
#include <QEnterEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QRegularExpression>
#include <QTextBlock>
#include <QResizeEvent>
#include <QTextFormat>
#include <algorithm>

namespace fpga::gui {
RuleSetComboBox::RuleSetComboBox(QWidget* parent):QComboBox(parent) {
    addItem(QStringLiteral("GJB 10157—2021"),QStringLiteral("GJB10157-2021"));
    addItem(QStringLiteral("GJB 9765—2020"),QStringLiteral("GJB9765-2020"));
    setMinimumSize(245,48);setAccessibleName(tr("分析规则集"));
    popup_=new QFrame(this,Qt::Popup|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint);
    popup_->setObjectName("ruleSetPopup");popup_->setAccessibleName(tr("选择规则集"));
    popup_->setAttribute(Qt::WA_TranslucentBackground,true);
    auto* outerLay=new QVBoxLayout(popup_);outerLay->setContentsMargins(0,0,0,0);outerLay->setSpacing(0);
    auto* card=new QFrame(popup_);card->setObjectName("ruleSetPopupCard");
    outerLay->addWidget(card);
    auto* layout=new QVBoxLayout(card);layout->setContentsMargins(6,6,6,6);layout->setSpacing(4);
    for(int i=0;i<2;++i) {
        auto* button=new QPushButton(card);button->setObjectName("ruleOption");button->setCheckable(true);
        button->setMinimumHeight(62);button->setAccessibleName(itemText(i)+(i==0?" · Verilog / SystemVerilog":" · VHDL"));
        auto* row=new QHBoxLayout(button);row->setContentsMargins(13,9,13,9);row->setSpacing(12);
        auto* symbol=new QLabel(i==0?QStringLiteral("‹›"):QStringLiteral("⋈"));symbol->setObjectName("ruleOptionSymbol");symbol->setFixedWidth(25);
        auto* texts=new QVBoxLayout;texts->setSpacing(3);
        auto* title=new QLabel(itemText(i));title->setObjectName("ruleOptionTitle");
        auto* subtitle=new QLabel(i==0?QStringLiteral("Verilog / SystemVerilog"):QStringLiteral("VHDL"));subtitle->setObjectName("ruleOptionSubtitle");
        texts->addWidget(title);texts->addWidget(subtitle);
        auto* check=new QLabel;check->setObjectName("ruleOptionCheck");check->setFixedWidth(18);
        row->addWidget(symbol);row->addLayout(texts,1);row->addWidget(check);
        for(auto* label:button->findChildren<QLabel*>())label->setAttribute(Qt::WA_TransparentForMouseEvents);
        button->installEventFilter(this);options_.push_back(button);layout->addWidget(button);
        connect(button,&QPushButton::clicked,this,[this,i]{setCurrentIndex(i);hidePopup();setFocus(Qt::PopupFocusReason);});
    }
    connect(this,&QComboBox::currentIndexChanged,this,[this]{update();});
}
void RuleSetComboBox::setDark(bool dark) {
    dark_=dark;auto colors=palette();colors.setColor(QPalette::Window,QColor(dark?"#111113":"#f5f5f7"));colors.setColor(QPalette::Base,QColor(dark?"#1c1c1e":"#ffffff"));colors.setColor(QPalette::Text,QColor(dark?"#f5f5f7":"#1d1d1f"));colors.setColor(QPalette::Highlight,QColor(dark?"#72b7ff":"#0066cc"));setPalette(colors);popup_->setPalette(colors);popup_->setStyleSheet(studioStyleSheet(dark));update();
}
void RuleSetComboBox::showPopup() {
    if(!isEnabled())return;
    for(int i=0;i<options_.size();++i){options_[i]->setChecked(i==currentIndex());options_[i]->findChild<QLabel*>("ruleOptionCheck")->setText(i==currentIndex()?QStringLiteral("✓"):QString{});}
    popup_->setPalette(palette());popup_->setStyleSheet(studioStyleSheet(dark_));popup_->setFixedSize(std::max(width(),300),140);
    auto point=mapToGlobal(QPoint(0,height()+6));
    if(const auto* activeScreen=screen()?screen():QApplication::primaryScreen()) {
        const auto available=activeScreen->availableGeometry();
        point.setX(std::clamp(point.x(),available.left(),std::max(available.left(),available.right()-popup_->width())));
        if(point.y()+popup_->height()>available.bottom())point.setY(mapToGlobal(QPoint(0,0)).y()-popup_->height()-6);
    }
    popup_->move(point);popup_->ensurePolished();popup_->layout()->activate();popup_->show();options_[std::max(0,currentIndex())]->setFocus(Qt::PopupFocusReason);update();
}
void RuleSetComboBox::mousePressEvent(QMouseEvent* event) {
    if(event->button()==Qt::LeftButton){setFocus(Qt::MouseFocusReason);if(popup_->isVisible())hidePopup();else showPopup();event->accept();return;}
    QComboBox::mousePressEvent(event);
}
void RuleSetComboBox::keyPressEvent(QKeyEvent* event) {
    if(event->key()==Qt::Key_Space||event->key()==Qt::Key_Return||event->key()==Qt::Key_Enter||event->key()==Qt::Key_Down){showPopup();event->accept();return;}
    if(event->key()==Qt::Key_Escape){hidePopup();event->accept();return;}
    QComboBox::keyPressEvent(event);
}
void RuleSetComboBox::hidePopup(){popup_->hide();QComboBox::hidePopup();update();}
bool RuleSetComboBox::eventFilter(QObject* object,QEvent* event) {
    if(event->type()==QEvent::KeyPress){auto* key=static_cast<QKeyEvent*>(event);auto* button=qobject_cast<QPushButton*>(object);const auto index=options_.indexOf(button);
        if(key->key()==Qt::Key_Escape){hidePopup();setFocus();return true;}
        if(key->key()==Qt::Key_Up||key->key()==Qt::Key_Down){options_[(index+(key->key()==Qt::Key_Down?1:options_.size()-1))%options_.size()]->setFocus();return true;}
        if(key->key()==Qt::Key_Home||key->key()==Qt::Key_End){options_[key->key()==Qt::Key_Home?0:options_.size()-1]->setFocus();return true;}
        if(key->key()==Qt::Key_Return||key->key()==Qt::Key_Enter){button->click();return true;}
    }
    return QComboBox::eventFilter(object,event);
}
void RuleSetComboBox::paintEvent(QPaintEvent*) {
    const bool dark=dark_;
    QPainter painter(this);painter.setRenderHint(QPainter::Antialiasing);
    const QColor border=hasFocus()||popup_->isVisible()?palette().color(QPalette::Highlight):QColor(dark?"#2E3342":"#D8DCE6");
    painter.setPen(QPen(border,hasFocus()||popup_->isVisible()?1.6:1.0));
    painter.setBrush(QColor(dark?"#1E212A":"#FFFFFF"));
    painter.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1),9,9);
    painter.setOpacity(isEnabled()?1.0:0.5);
    // Subtle Apple-style icon pill badge on the left
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(dark?"#1B3554":"#E7F2FE"));
    painter.drawRoundedRect(QRectF(9,9,30,height()-18),7,7);
    painter.setPen(palette().color(QPalette::Highlight));
    auto symbolFont=font();symbolFont.setPixelSize(16);symbolFont.setWeight(QFont::DemiBold);painter.setFont(symbolFont);
    painter.drawText(QRect(9,9,30,height()-18),Qt::AlignCenter,currentIndex()==0?QStringLiteral("‹›"):QStringLiteral("⋈"));
    auto titleFont=font();titleFont.setPixelSize(12);titleFont.setWeight(QFont::DemiBold);painter.setFont(titleFont);
    painter.setPen(QColor(dark?"#F2F4F8":"#1A1D24"));
    painter.drawText(QRect(47,6,width()-74,19),Qt::AlignVCenter,itemText(currentIndex()));
    auto detailFont=font();detailFont.setPixelSize(10);painter.setFont(detailFont);
    painter.setPen(QColor(dark?"#97A0B3":"#5E6574"));
    painter.drawText(QRect(47,25,width()-74,16),Qt::AlignVCenter,currentIndex()==0?QStringLiteral("Verilog / SystemVerilog"):QStringLiteral("VHDL"));
    QPainterPath arrow;const auto x=width()-19.0,y=height()/2.0;arrow.moveTo(x-3.8,y-1.8);arrow.lineTo(x,y+2.2);arrow.lineTo(x+3.8,y-1.8);
    painter.setPen(QPen(QColor(dark?"#97A0B3":"#5E6574"),1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));painter.drawPath(arrow);
}

StudioComboBox::StudioComboBox(QWidget* parent) : QComboBox(parent) {
    setMinimumHeight(34);
    setCursor(Qt::PointingHandCursor);
    popup_ = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    popup_->setObjectName(QStringLiteral("studioComboPopup"));
    popup_->setAttribute(Qt::WA_TranslucentBackground, true);
    popup_->installEventFilter(this);

    auto* outerLay = new QVBoxLayout(popup_);
    outerLay->setContentsMargins(0, 0, 0, 0);
    outerLay->setSpacing(0);

    card_ = new QFrame(popup_);
    card_->setObjectName(QStringLiteral("studioComboPopupCard"));
    outerLay->addWidget(card_);

    auto* cardLay = new QVBoxLayout(card_);
    cardLay->setContentsMargins(5, 5, 5, 5);
    cardLay->setSpacing(0);

    scrollArea_ = new QScrollArea(card_);
    scrollArea_->setObjectName(QStringLiteral("studioComboScroll"));
    scrollArea_->setFrameShape(QFrame::NoFrame);
    scrollArea_->setWidgetResizable(true);
    scrollArea_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea_->viewport()->setAutoFillBackground(false);

    optionsHost_ = new QWidget(scrollArea_);
    optionsHost_->setObjectName(QStringLiteral("studioComboHost"));
    optionsLayout_ = new QVBoxLayout(optionsHost_);
    optionsLayout_->setContentsMargins(0, 0, 0, 0);
    optionsLayout_->setSpacing(2);
    scrollArea_->setWidget(optionsHost_);
    cardLay->addWidget(scrollArea_);

    connect(this, &QComboBox::currentIndexChanged, this, [this] { update(); });
}

void StudioComboBox::setDark(bool dark) {
    hasExplicitDark_ = true;
    dark_ = dark;
    update();
}

bool StudioComboBox::effectiveDark() const {
    if (hasExplicitDark_) return dark_;
    const QWidget* ref = window() ? window() : this;
    return ref->palette().color(QPalette::Window).lightness() < 128;
}

void StudioComboBox::rebuildPopupOptions() {
    for (auto* btn : options_) {
        optionsLayout_->removeWidget(btn);
        btn->deleteLater();
    }
    options_.clear();

    const int itemCount = count();
    const int cur = currentIndex();
    for (int i = 0; i < itemCount; ++i) {
        auto* btn = new QPushButton(optionsHost_);
        btn->setObjectName(QStringLiteral("studioComboOption"));
        btn->setCheckable(true);
        btn->setChecked(i == cur);
        btn->setFixedHeight(32);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setAccessibleName(itemText(i));

        auto* row = new QHBoxLayout(btn);
        row->setContentsMargins(10, 0, 10, 0);
        row->setSpacing(8);
        auto* label = new QLabel(itemText(i), btn);
        label->setObjectName(i == cur ? QStringLiteral("studioComboOptionTextSelected")
                                      : QStringLiteral("studioComboOptionText"));
        auto* check = new QLabel(i == cur ? QStringLiteral("✓") : QString(), btn);
        check->setObjectName(QStringLiteral("studioComboOptionCheck"));
        check->setFixedWidth(16);
        check->setAlignment(Qt::AlignCenter);
        row->addWidget(label, 1);
        row->addWidget(check);
        for (auto* child : btn->findChildren<QLabel*>()) {
            child->setAttribute(Qt::WA_TransparentForMouseEvents);
        }
        btn->installEventFilter(this);
        optionsLayout_->addWidget(btn);
        options_.push_back(btn);
        connect(btn, &QPushButton::clicked, this, [this, i] {
            setCurrentIndex(i);
            hidePopup();
            setFocus(Qt::PopupFocusReason);
        });
    }
}

void StudioComboBox::showPopup() {
    if (!isEnabled() || count() == 0) return;
    const bool dark = effectiveDark();
    rebuildPopupOptions();
    popup_->setStyleSheet(studioStyleSheet(dark));

    const QFontMetrics fm(font());
    int maxTextWidth = 0;
    for (int i = 0; i < count(); ++i) {
        maxTextWidth = std::max(maxTextWidth, fm.horizontalAdvance(itemText(i)));
    }
    const int visibleRows = std::min(count(), 10);
    const bool needsScroll = count() > 10;
    const int popupWidth = std::max(width(), maxTextWidth + (needsScroll ? 68 : 54));
    const int contentHeight = visibleRows * 32 + std::max(0, visibleRows - 1) * 2;
    const int popupHeight = contentHeight + 12;

    int finalWidth = popupWidth;
    auto point = mapToGlobal(QPoint(0, height() + 4));
    if (const auto* activeScreen = screen() ? screen() : QApplication::primaryScreen()) {
        const auto available = activeScreen->availableGeometry();
        finalWidth = std::min(finalWidth, std::max(180, available.width() - 24));
        point.setX(std::clamp(point.x(), available.left() + 8,
            std::max(available.left() + 8, available.right() - finalWidth - 8)));
        if (point.y() + popupHeight > available.bottom() - 8) {
            point.setY(std::max(available.top() + 8, mapToGlobal(QPoint(0, 0)).y() - popupHeight - 4));
        }
    }
    popup_->setFixedSize(finalWidth, popupHeight);
    popup_->move(point);
    popup_->ensurePolished();
    popup_->layout()->activate();
    popup_->show();
    if (!options_.isEmpty()) {
        const int idx = std::clamp(currentIndex(), 0, static_cast<int>(options_.size()) - 1);
        options_[idx]->setFocus(Qt::PopupFocusReason);
        scrollArea_->ensureWidgetVisible(options_[idx], 0, 8);
    }
    update();
}

void StudioComboBox::hidePopup() {
    if (popup_) popup_->hide();
    QComboBox::hidePopup();
    update();
}

void StudioComboBox::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        setFocus(Qt::MouseFocusReason);
        if (popup_->isVisible()) hidePopup();
        else showPopup();
        event->accept();
        return;
    }
    QComboBox::mousePressEvent(event);
}

void StudioComboBox::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Return ||
        event->key() == Qt::Key_Enter || event->key() == Qt::Key_Down) {
        showPopup();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        hidePopup();
        event->accept();
        return;
    }
    QComboBox::keyPressEvent(event);
}

void StudioComboBox::enterEvent(QEnterEvent* event) {
    hovered_ = true;
    update();
    QComboBox::enterEvent(event);
}

void StudioComboBox::leaveEvent(QEvent* event) {
    hovered_ = false;
    update();
    QComboBox::leaveEvent(event);
}

bool StudioComboBox::eventFilter(QObject* object, QEvent* event) {
    if (object == popup_ && event->type() == QEvent::Hide) {
        update();
    } else if (event->type() == QEvent::KeyPress && !options_.isEmpty()) {
        auto* key = static_cast<QKeyEvent*>(event);
        auto* button = qobject_cast<QPushButton*>(object);
        const int index = options_.indexOf(button);
        if (key->key() == Qt::Key_Escape) {
            hidePopup();
            setFocus();
            return true;
        }
        if ((key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) && index >= 0) {
            const int next = (index + (key->key() == Qt::Key_Down ? 1 : options_.size() - 1)) % options_.size();
            options_[next]->setFocus();
            scrollArea_->ensureWidgetVisible(options_[next], 0, 8);
            return true;
        }
        if (key->key() == Qt::Key_Home || key->key() == Qt::Key_End) {
            const int target = key->key() == Qt::Key_Home ? 0 : options_.size() - 1;
            options_[target]->setFocus();
            scrollArea_->ensureWidgetVisible(options_[target], 0, 8);
            return true;
        }
        if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && button) {
            button->click();
            return true;
        }
    }
    return QComboBox::eventFilter(object, event);
}

void StudioComboBox::paintEvent(QPaintEvent*) {
    const bool dark = effectiveDark();
    const bool open = popup_ && popup_->isVisible();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QColor border = (hasFocus() || open)
        ? QColor(dark ? "#4DA3FF" : "#0071E3")
        : hovered_
            ? QColor(dark ? "#3D4456" : "#BCC3D2")
            : QColor(dark ? "#2E3342" : "#D8DCE6");
    const QColor bg = isEnabled()
        ? QColor(dark ? "#1E212A" : "#FFFFFF")
        : QColor(dark ? "#16181F" : "#F4F5F7");
    painter.setPen(QPen(border, (hasFocus() || open) ? 1.5 : 1.0));
    painter.setBrush(bg);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.8, 0.8, -0.8, -0.8), 7.5, 7.5);

    painter.setOpacity(isEnabled() ? 1.0 : 0.5);
    painter.setPen(QColor(dark ? "#F2F4F8" : "#1A1D24"));
    const QRect textRect(11, 0, std::max(0, width() - 38), height());
    const QString shown = fontMetrics().elidedText(currentText(), Qt::ElideRight, textRect.width());
    painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, shown);

    QPainterPath arrow;
    const double x = width() - 16.0;
    const double y = height() / 2.0;
    if (open) {
        arrow.moveTo(x - 3.6, y + 1.8);
        arrow.lineTo(x, y - 2.0);
        arrow.lineTo(x + 3.6, y + 1.8);
    } else {
        arrow.moveTo(x - 3.6, y - 1.8);
        arrow.lineTo(x, y + 2.0);
        arrow.lineTo(x + 3.6, y - 1.8);
    }
    painter.setPen(QPen(QColor(dark ? "#97A0B3" : "#5E6574"), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(arrow);
}
HdlHighlighter::HdlHighlighter(QTextDocument* document):QSyntaxHighlighter(document){}
void HdlHighlighter::setDark(bool dark){dark_=dark;rehighlight();}
void HdlHighlighter::highlightBlock(const QString& text) {
    static const QRegularExpression keyword(QStringLiteral(R"(\b(module|endmodule|input|output|inout|wire|reg|logic|always|always_ff|always_comb|always_latch|assign|begin|end|if|else|elsif|posedge|negedge|parameter|localparam|case|casex|casez|endcase|default|generate|endgenerate|function|endfunction|task|endtask|for|while|entity|architecture|signal|variable|constant|process|then|is|of|port|generic|component|library|use|when|others|downto|to|std_logic|std_logic_vector|rising_edge|falling_edge)\b)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression number(QStringLiteral(R"(\b[0-9]+(?:'[sS]?[bBoOdDhH][a-fA-F0-9_xXzZ?]+)?)"));

    QTextCharFormat keywordFmt;
    keywordFmt.setForeground(QColor(dark_ ? "#C678DD" : "#9B2393"));
    QTextCharFormat numberFmt;
    numberFmt.setForeground(QColor(dark_ ? "#61AFEF" : "#1C00CF"));
    QTextCharFormat stringFmt;
    stringFmt.setForeground(QColor(dark_ ? "#E5C07B" : "#C41A16"));
    QTextCharFormat lineCommentFmt;
    lineCommentFmt.setForeground(QColor(dark_ ? "#7F8C98" : "#5D6C79"));
    QTextCharFormat blockCommentFmt;
    blockCommentFmt.setForeground(QColor(dark_ ? "#98b7a0" : "#65756a"));

    auto highlightCodeSpan = [&](int start, int length) {
        if (length <= 0) return;
        const QString slice = text.mid(start, length);
        for (auto it = keyword.globalMatch(slice); it.hasNext();) {
            const auto m = it.next();
            setFormat(start + m.capturedStart(), m.capturedLength(), keywordFmt);
        }
        for (auto it = number.globalMatch(slice); it.hasNext();) {
            const auto m = it.next();
            setFormat(start + m.capturedStart(), m.capturedLength(), numberFmt);
        }
    };

    const int n = static_cast<int>(text.size());
    bool inBlock = previousBlockState() == 1;
    setCurrentBlockState(0);

    int i = 0;
    int codeStart = inBlock ? -1 : 0;
    int blockStart = inBlock ? 0 : -1;

    while (i < n) {
        if (inBlock) {
            if (i + 1 < n && text[i] == QLatin1Char('*') && text[i + 1] == QLatin1Char('/')) {
                i += 2;
                setFormat(blockStart, i - blockStart, blockCommentFmt);
                inBlock = false;
                blockStart = -1;
                codeStart = i;
                continue;
            }
            ++i;
            continue;
        }

        const QChar ch = text[i];
        const QChar next = (i + 1 < n) ? text[i + 1] : QChar();

        // Single-line comments (// or --): consume to end of line so //*** never starts a block comment.
        if ((ch == QLatin1Char('/') && next == QLatin1Char('/')) ||
            (ch == QLatin1Char('-') && next == QLatin1Char('-'))) {
            if (codeStart >= 0 && i > codeStart) highlightCodeSpan(codeStart, i - codeStart);
            setFormat(i, n - i, lineCommentFmt);
            codeStart = -1;
            i = n;
            break;
        }

        // Multi-line block comment start: /*
        if (ch == QLatin1Char('/') && next == QLatin1Char('*')) {
            if (codeStart >= 0 && i > codeStart) highlightCodeSpan(codeStart, i - codeStart);
            codeStart = -1;
            inBlock = true;
            blockStart = i;
            i += 2;
            continue;
        }

        // String literal: "..." (ignore // or /* inside strings)
        if (ch == QLatin1Char('"')) {
            if (codeStart >= 0 && i > codeStart) highlightCodeSpan(codeStart, i - codeStart);
            const int strStart = i++;
            while (i < n) {
                if (text[i] == QLatin1Char('\\') && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (text[i] == QLatin1Char('"')) {
                    ++i;
                    break;
                }
                ++i;
            }
            setFormat(strStart, i - strStart, stringFmt);
            codeStart = i;
            continue;
        }

        ++i;
    }

    if (inBlock) {
        setFormat(blockStart, n - blockStart, blockCommentFmt);
        setCurrentBlockState(1);
    } else if (codeStart >= 0 && n > codeStart) {
        highlightCodeSpan(codeStart, n - codeStart);
    }
}
namespace {
class Gutter final : public QWidget {
public:
    explicit Gutter(SourceEditor* editor) : QWidget(editor), editor_(editor) {
        setObjectName("sourceGutter");
        setCursor(Qt::PointingHandCursor);
    }
    void paintEvent(QPaintEvent* e) override { editor_->paintGutter(e); }
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) {
            editor_->selectLineAtY(static_cast<int>(e->position().y()));
            e->accept();
            return;
        }
        QWidget::mousePressEvent(e);
    }
private:
    SourceEditor* editor_;
};
}
SourceEditor::SourceEditor(QWidget* parent):QPlainTextEdit(parent) {
    gutter_=new Gutter(this);highlighter_=new HdlHighlighter(document());
    setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    viewport()->setCursor(Qt::IBeamCursor);
    connect(this,&QPlainTextEdit::blockCountChanged,this,[this]{setViewportMargins(gutterWidth(),0,0,0);});
    connect(this,&QPlainTextEdit::updateRequest,this,[this](const QRect& r,int dy){if(dy)gutter_->scroll(0,dy);else gutter_->update(0,r.y(),gutter_->width(),r.height());});
    connect(this,&QPlainTextEdit::cursorPositionChanged,this,[this]{highlightLine();});
    connect(this,&QPlainTextEdit::selectionChanged,this,[this]{highlightLine();});
    connect(this,&QPlainTextEdit::textChanged,this,[this]{highlightLine();});
    setViewportMargins(gutterWidth(),0,0,0);setTabStopDistance(fontMetrics().horizontalAdvance(' ')*4);
    setDark(false);
}
void SourceEditor::setEditorFont(const QFont& f) {
    QPlainTextEdit::setFont(f);
    if (document()) document()->setDefaultFont(f);
    if (gutter_) gutter_->setFont(f);
    setViewportMargins(gutterWidth(), 0, 0, 0);
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
    if (gutter_) gutter_->update();
    viewport()->update();
}
void SourceEditor::selectLineAtY(int y) {
    auto block = firstVisibleBlock();
    while (block.isValid()) {
        const auto geom = blockBoundingGeometry(block).translated(contentOffset());
        if (y >= geom.top() && y <= geom.bottom()) {
            QTextCursor cursor(block);
            setTextCursor(cursor);
            setFocus(Qt::MouseFocusReason);
            break;
        }
        if (geom.top() > y) break;
        block = block.next();
    }
}
int SourceEditor::gutterWidth()const{return 30+fontMetrics().horizontalAdvance('9')*std::max(2,static_cast<int>(QString::number(blockCount()).size()));}
void SourceEditor::resizeEvent(QResizeEvent* event){QPlainTextEdit::resizeEvent(event);const auto r=contentsRect();gutter_->setGeometry(r.left(),r.top(),gutterWidth(),r.height());}
void SourceEditor::setDark(bool dark){
    dark_=dark;
    QPalette pal = palette();
    const QColor selBg(dark_ ? "#38BDF8" : "#7DD3FC");
    const QColor selFg(dark_ ? "#0B1120" : "#0F172A");
    pal.setColor(QPalette::Highlight, selBg);
    pal.setColor(QPalette::HighlightedText, selFg);
    pal.setColor(QPalette::Inactive, QPalette::Highlight, QColor(dark_ ? "#1E4D6B" : "#BAE6FD"));
    pal.setColor(QPalette::Inactive, QPalette::HighlightedText, QColor(dark_ ? "#E2E8F0" : "#0F172A"));
    setPalette(pal);
    highlighter_->setDark(dark);
    gutter_->update();
    highlightLine();
}
void SourceEditor::setDiagnostics(const QMap<int, int>& lineSeverities){diagnostics_=lineSeverities;gutter_->update();highlightLine();}
void SourceEditor::setSearchHighlight(const QString& query, bool matchCase, bool wholeWord,
                                      int activeStart, int activeLength) {
    searchQuery_ = query;
    searchMatchCase_ = matchCase;
    searchWholeWord_ = wholeWord;
    searchActiveStart_ = activeStart;
    searchActiveLength_ = activeLength;
    highlightLine();
}
void SourceEditor::clearSearchHighlight() {
    if (searchQuery_.isEmpty() && searchActiveStart_ < 0) return;
    searchQuery_.clear();
    searchActiveStart_ = -1;
    searchActiveLength_ = 0;
    highlightLine();
}
void SourceEditor::highlightLine(){
    if (document()->isEmpty()) {
        setExtraSelections({});
        return;
    }
    QList<QTextEdit::ExtraSelection> selections;
    for(auto it=diagnostics_.cbegin();it!=diagnostics_.cend();++it){
        const auto block=document()->findBlockByLineNumber(it.key()-1);
        if(!block.isValid())continue;
        QTextEdit::ExtraSelection diag;
        const int rank=it.value();
        QColor tint=rank==1?(dark_?QColor(180,35,50,52):QColor(254,226,226,155))
                   :rank==2?(dark_?QColor(180,115,20,48):QColor(254,243,199,160))
                           :(dark_?QColor(40,95,165,42):QColor(219,234,254,130));
        diag.format.setBackground(tint);
        diag.format.setProperty(QTextFormat::FullWidthSelection,true);
        diag.cursor=QTextCursor(block);
        diag.cursor.clearSelection();
        selections.push_back(diag);
    }
    QTextEdit::ExtraSelection line;
    line.format.setBackground(QColor(dark_?"#173653":"#eaf2ff"));
    line.format.setProperty(QTextFormat::FullWidthSelection,true);
    line.cursor=textCursor();
    line.cursor.clearSelection();
    selections.push_back(line);

    // Smart occurrence highlighting when user selects a single HDL identifier
    if (searchQuery_.isEmpty()) {
        const QTextCursor selCur = textCursor();
        if (selCur.hasSelection()) {
            const QString selectedText = selCur.selectedText();
            static const QRegularExpression kIdentRe(QStringLiteral("^[A-Za-z_][A-Za-z0-9_$]{1,79}$"));
            if (kIdentRe.match(selectedText).hasMatch()) {
                QTextCursor scan(document());
                const int selStart = selCur.selectionStart();
                const int selEnd = selCur.selectionEnd();
                int occCount = 0;
                constexpr int kMaxOccurrences = 500;
                while (occCount < kMaxOccurrences) {
                    scan = document()->find(selectedText, scan,
                                            QTextDocument::FindWholeWords | QTextDocument::FindCaseSensitively);
                    if (scan.isNull()) break;
                    if (scan.selectionStart() == selStart && scan.selectionEnd() == selEnd) {
                        continue;
                    }
                    QTextEdit::ExtraSelection occ;
                    occ.format.setBackground(QColor(dark_ ? "#164E63" : "#CCFBF1"));
                    occ.format.setForeground(QColor(dark_ ? "#E0F2FE" : "#0F172A"));
                    occ.cursor = scan;
                    selections.push_back(occ);
                    ++occCount;
                }
            }
        }
    }

    if (!searchQuery_.isEmpty()) {
        QTextDocument::FindFlags flags;
        if (searchMatchCase_) flags |= QTextDocument::FindCaseSensitively;
        if (searchWholeWord_) flags |= QTextDocument::FindWholeWords;
        QTextCursor cursor(document());
        int matchCount = 0;
        constexpr int kMaxInlineHighlights = 2000;
        while (matchCount < kMaxInlineHighlights) {
            cursor = document()->find(searchQuery_, cursor, flags);
            if (cursor.isNull()) break;
            QTextEdit::ExtraSelection hit;
            const bool isActive = searchActiveStart_ >= 0 &&
                cursor.selectionStart() == searchActiveStart_ &&
                (cursor.selectionEnd() - cursor.selectionStart()) == searchActiveLength_;
            if (isActive) {
                hit.format.setBackground(QColor(dark_ ? "#22C55E" : "#4ADE80"));
                hit.format.setForeground(QColor(dark_ ? "#052E16" : "#0F172A"));
            } else {
                hit.format.setBackground(QColor(dark_ ? "#1E4620" : "#BBF7D0"));
                hit.format.setForeground(QColor(dark_ ? "#DCFCE7" : "#14532D"));
            }
            hit.cursor = cursor;
            selections.push_back(hit);
            ++matchCount;
        }
    }
    setExtraSelections(selections);
}
void SourceEditor::paintGutter(QPaintEvent* event){
    QPainter painter(gutter_);
    painter.setRenderHint(QPainter::Antialiasing,true);
    painter.fillRect(event->rect(),QColor(dark_?"#181B22":"#F6F7FA"));
    painter.setPen(QColor(dark_?"#2A2E3B":"#E2E5EE"));
    painter.drawLine(gutter_->width()-1,event->rect().top(),gutter_->width()-1,event->rect().bottom());
    auto block=firstVisibleBlock();
    int number=block.blockNumber();
    int top=qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom=top+qRound(blockBoundingRect(block).height());
    painter.setFont(font());
    while(block.isValid()&&top<=event->rect().bottom()){
        if(block.isVisible()&&bottom>=event->rect().top()){
            const int lineNo=number+1;
            const auto diagIt=diagnostics_.constFind(lineNo);
            if(diagIt!=diagnostics_.cend()){
                const int rank=diagIt.value();
                const QColor dot=rank==1?QColor(dark_?"#FF6961":"#D92D20")
                                :rank==2?QColor(dark_?"#FFD60A":"#D97706")
                                        :QColor(dark_?"#4DA3FF":"#0071E3");
                painter.setPen(Qt::NoPen);
                painter.setBrush(dot);
                const int cy=top+fontMetrics().height()/2;
                painter.drawEllipse(QPointF(8.0, static_cast<qreal>(cy)), 3.5, 3.5);
            }
            painter.setPen(QColor(dark_?"#6F778A":"#8C93A4"));
            painter.drawText(14,top,gutter_->width()-22,fontMetrics().height(),Qt::AlignRight,QString::number(lineNo));
        }
        block=block.next();top=bottom;bottom=top+qRound(blockBoundingRect(block).height());++number;
    }
}

QString studioStyleSheet(bool dark) {
    QString css=QStringLiteral(R"(
        QWidget { color: @ink; font-size: 13px; @uiFontDecl }
        QMainWindow, QWidget#workbench { background: @page; }
        QMenuBar { background: @page; color: @ink; border-bottom: 1px solid @border; padding: 2px 6px; spacing: 2px; }
        QMenuBar::item { background: transparent; padding: 5px 10px; border-radius: 6px; }
        QMenuBar::item:selected { background: @navHover; color: @ink; }
        QMenuBar::item:pressed { background: @selection; color: @accent; }
        QWidget#navigation { background: @sidebar; border-right: 1px solid @border; }
        QLabel#brandTitle { font-size: 15px; font-weight: 700; letter-spacing: -0.2px; }
        QLabel#caption { color: @secondary; font-size: 11px; }
        QLabel#heading { font-size: 20px; font-weight: 700; letter-spacing: -0.3px; }
        QLabel#metricValue { font-size: 24px; font-weight: 700; letter-spacing: -0.4px; }
        QMenuBar { background: @surface; color: @ink; border-bottom: 1px solid @border; }
        QMenuBar::item { padding: 4px 10px; border-radius: 5px; }
        QMenuBar::item:selected { background: @selection; color: @accent; }
        QHeaderView { background: @subtle; border: 0; }
        QTableCornerButton::section { background: @subtle; border: 0; }
        QComboBox { combobox-popup: 0; background: @surface; color: @ink; border: 1px solid @border; border-radius: 7px; padding: 6px 26px 6px 10px; }
        QComboBox:hover { border-color: @borderStrong; }
        QComboBox:focus, QComboBox:on { border: 1.5px solid @accent; }
        QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; border: 0; width: 24px; background: transparent; }
        QComboBox QAbstractItemView { background-color: @surface; color: @ink; border: 1px solid @borderStrong; border-radius: 9px; padding: 5px; outline: 0; selection-background-color: @selection; selection-color: @accent; }
        QComboBox QAbstractItemView::item { padding: 7px 12px; min-height: 20px; border-radius: 6px; background: transparent; color: @ink; }
        QComboBox QAbstractItemView::item:hover { background: @subtle; color: @ink; }
        QComboBox QAbstractItemView::item:selected { background: @selection; color: @accent; font-weight: 600; }
        QStatusBar { background: @surface; color: @secondary; border-top: 1px solid @border; padding: 5px 10px; font-size: 11px; }
        QPushButton { background: @surface; color: @ink; border: 1px solid @border; border-radius: 7px; padding: 7px 13px; min-height: 16px; font-weight: 500; outline: 0; }
        QPushButton:hover { background: @subtle; border-color: @borderStrong; }
        QPushButton:pressed { background: @selection; border-color: @accent; }
        QPushButton:focus { border: 1.5px solid @accent; }
        QPushButton:disabled { color: @muted; background: @subtle; border-color: @border; }
        QPushButton#primary { color: #FFFFFF; background: @primary; border: 1px solid @primary; font-weight: 600; }
        QPushButton#primary:hover { background: @primaryHover; border-color: @primaryHover; }
        QPushButton#primary:pressed { background: @primaryPressed; }
        QPushButton#primary:disabled { color: @muted; background: @subtle; border-color: @border; }
        QPushButton[nav="true"] { text-align: left; border: 0; border-radius: 7px; background: transparent; padding: 8px 12px; color: @secondary; font-weight: 500; }
        QPushButton[nav="true"]:hover { background: @navHover; color: @ink; }
        QPushButton[nav="true"]:checked { background: @selection; color: @accent; font-weight: 600; }
        QFrame#severitySegmentedBar { background: @subtle; border: 1px solid @border; border-radius: 8px; }
        QPushButton[filter="true"] { border: 0; border-radius: 6px; padding: 5px 11px; background: transparent; color: @secondary; font-size: 12px; font-weight: 500; }
        QPushButton[filter="true"]:hover { color: @ink; }
        QPushButton[filter="true"]:checked { background: @surface; color: @ink; font-weight: 600; border: 1px solid @border; }
        QWidget#metricCard { background: @surface; border: 1px solid @border; border-radius: 12px; }
        QWidget#metricCard:hover { border-color: @borderStrong; }
        QWidget#panel, QWidget#codePanel { background: @surface; border: 1px solid @border; border-radius: 11px; }
        QLabel#panelTitle { background: transparent; color: @secondary; font-size: 11px; font-weight: 600; }
        QFrame#tablePanel, QFrame#statisticsPanel { background: @surface; border: 1px solid @border; border-radius: 11px; }
        QLabel#tablePanelTitle, QWidget#statisticsTitleBar { background: @subtle; color: @ink; font-weight: 600; font-size: 12px; border-bottom: 1px solid @border; border-top-left-radius: 10px; border-top-right-radius: 10px; }
        QLabel#statisticsPanelTitle { color: @ink; font-weight: 600; font-size: 12px; }
        QLabel#notice { color: @secondary; background: transparent; font-size: 11px; padding: 6px 4px; }
        QPlainTextEdit { color: @ink; background: @surface; border: 0; padding: 10px; selection-background-color: @textSelection; selection-color: @textSelectionInk; }
        QPlainTextEdit#sourceEditor { selection-background-color: @textSelection; selection-color: @textSelectionInk; }
        QToolButton#editorToolBtn { background: @subtle; color: @secondary; border: 1px solid @border; border-radius: 6px; padding: 2px 9px; font-size: 11.5px; font-weight: 500; min-height: 22px; }
        QToolButton#editorToolBtn:hover { background: @navHover; color: @ink; border-color: @borderStrong; }
        QToolButton#editorToolBtn::menu-indicator { image: none; width: 0px; }
        QTreeWidget { background: transparent; color: @ink; border: 0; outline: 0; show-decoration-selected: 0; }
        QTreeWidget::item { padding: 4px 4px; border-radius: 6px; border: none; outline: none; }
        QTreeWidget::item:hover { background: @navHover; }
        QTreeWidget::item:selected { background: @selection; color: @accent; font-weight: 500; }
        QTreeWidget::branch { background: transparent; border: none; image: none; }
        QTreeWidget::branch:hover, QTreeWidget::branch:selected, QTreeWidget::branch:selected:active, QTreeWidget::branch:selected:!active { background: transparent; border: none; }
        QTreeWidget::branch:has-children:!has-siblings:closed, QTreeWidget::branch:closed:has-children:has-siblings { background: transparent; border: none; image: url(:/branding/tree-closed-@theme.png); }
        QTreeWidget::branch:open:has-children:!has-siblings, QTreeWidget::branch:open:has-children:has-siblings { background: transparent; border: none; image: url(:/branding/tree-open-@theme.png); }
        QTableWidget { background: @surface; alternate-background-color: @subtle; color: @ink; border: 0; gridline-color: @grid; selection-background-color: @selection; selection-color: @ink; outline: 0; }
        QTableWidget::item { padding: 6px 10px; border-bottom: 1px solid @grid; }
        QTableWidget::item:selected { background: @selection; color: @ink; }
        QHeaderView::section { background: @subtle; color: @secondary; border: 0; border-right: 1px solid @grid; border-bottom: 1px solid @border; padding: 8px 10px; font-size: 11px; font-weight: 600; }
        QLineEdit { background: @subtle; color: @ink; border: 1px solid @border; border-radius: 7px; padding: 6px 10px; min-height: 16px; selection-background-color: @selection; }
        QLineEdit:hover { border-color: @borderStrong; }
        QLineEdit:focus { background: @surface; border: 1.5px solid @accent; }
        QMenu, QDialog, QFileDialog { background: @surface; color: @ink; }
        QMenu { border: 1px solid @border; padding: 5px; border-radius: 9px; }
        QMenu::item { padding: 7px 18px; border-radius: 5px; }
        QMenu::item:selected { background: @primary; color: #FFFFFF; }
        QFrame#ruleSetPopup, QFrame#studioComboPopup { background: transparent; border: 0; }
        QFrame#ruleSetPopupCard { background: @surface; border: 1px solid @borderStrong; border-radius: 12px; }
        QFrame#studioComboPopupCard { background: @surface; border: 1px solid @borderStrong; border-radius: 10px; }
        QScrollArea#studioComboScroll, QWidget#studioComboHost { background: transparent; border: 0; }
        QPushButton#studioComboOption { min-height: 32px; max-height: 32px; border: 0; border-radius: 6px; background: transparent; padding: 0; text-align: left; }
        QPushButton#studioComboOption:hover, QPushButton#studioComboOption:focus { background: @subtle; }
        QPushButton#studioComboOption:checked { background: @selection; }
        QPushButton#studioComboOption QLabel { background: transparent; border: 0; }
        QLabel#studioComboOptionText { color: @ink; font-size: 13px; font-weight: 400; }
        QLabel#studioComboOptionTextSelected { color: @accent; font-size: 13px; font-weight: 600; }
        QLabel#studioComboOptionCheck { color: @accent; font-size: 13px; font-weight: 700; }
        QPushButton#ruleOption { min-height: 62px; max-height: 62px; border: 0; border-radius: 8px; background: @surface; padding: 0; text-align: left; }
        QPushButton#ruleOption:hover, QPushButton#ruleOption:focus { background: @subtle; border: 1px solid @accent; }
        QPushButton#ruleOption:checked { background: @selection; }
        QPushButton#ruleOption QLabel { background: transparent; border: 0; }
        QLabel#ruleOptionTitle { font-size: 12px; font-weight: 600; }
        QLabel#ruleOptionSubtitle { font-size: 11px; color: @secondary; }
        QLabel#ruleOptionSymbol, QLabel#ruleOptionCheck { color: @accent; font-size: 18px; }
        QSplitter::handle { background: transparent; }
        QSplitter::handle:hover { background: @accent; border-radius: 2px; }
        QTabWidget::pane { background: @surface; border: 1px solid @border; border-radius: 10px; top: -1px; }
        QTabWidget::tab-bar { alignment: left; }
        QTabBar::tab { color: @secondary; background: @subtle; padding: 8px 16px; margin-right: 4px; border: 1px solid @border; border-bottom: 0; border-top-left-radius: 8px; border-top-right-radius: 8px; font-size: 12px; font-weight: 500; }
        QTabBar::tab:selected { color: @ink; background: @surface; font-weight: 600; border-bottom: 2px solid @accent; }
        QTabBar::tab:hover:!selected { background: @navHover; color: @ink; }
        QTabBar#sourceTabs::tab { background: transparent; border: 0; border-bottom: 2px solid transparent; border-radius: 0; padding: 7px 14px; margin-right: 2px; font-size: 12px; }
        QTabBar#sourceTabs::tab:selected { color: @accent; background: @surface; border-bottom: 2px solid @accent; font-weight: 600; }
        QTabBar#sourceTabs::tab:hover:!selected { background: @subtle; color: @ink; }
        QCheckBox { spacing: 9px; padding: 6px 0; }
        QCheckBox::indicator, QTreeView::indicator, QTableView::indicator { width: 16px; height: 16px; background: transparent; border: none; }
        QCheckBox::indicator:unchecked, QTreeView::indicator:unchecked, QTableView::indicator:unchecked { image: url(:/branding/check-unchecked-@theme.png); }
        QCheckBox::indicator:checked, QTreeView::indicator:checked, QTableView::indicator:checked { image: url(:/branding/check-checked-@theme.png); }
        QCheckBox::indicator:indeterminate, QTreeView::indicator:indeterminate, QTableView::indicator:indeterminate { image: url(:/branding/check-partial-@theme.png); }
        QScrollBar:vertical { background: transparent; width: 7px; margin: 2px 1px; }
        QScrollBar:horizontal { background: transparent; height: 7px; margin: 1px 2px; }
        QScrollBar::handle { background: @scrollThumb; border-radius: 3px; min-height: 28px; min-width: 28px; }
        QScrollBar::handle:hover { background: @secondary; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
    )");
    const QList<QPair<QString,QString>> colors={
#ifdef _WIN32
        {"@uiFontDecl", QStringLiteral("font-family: \"Segoe UI\", \"Microsoft YaHei UI\", \"Microsoft YaHei\", sans-serif;")},
        {"@borderStrong",dark?"#4B536A":"#B0B9CA"},
        {"@border",dark?"#353C4E":"#CFD6E3"},
#else
        {"@uiFontDecl", QString()},
        {"@borderStrong",dark?"#434A5E":"#BFC6D4"},
        {"@border",dark?"#2E3342":"#DDE1EA"},
#endif
        {"@page",dark?"#13151A":"#F4F5F8"},
        {"@sidebar",dark?"#191C23":"#ECEEF3"},
        {"@surface",dark?"#1E212A":"#FFFFFF"},
        {"@subtle",dark?"#252934":"#F5F6FA"},
        {"@navHover",dark?"#272C38":"#E4E7EF"},
        {"@ink",dark?"#F2F4F8":"#1A1D24"},
        {"@secondary",dark?"#97A0B3":"#5E6574"},
        {"@muted",dark?"#636B7E":"#9CA3B2"},
        {"@grid",dark?"#272C38":"#ECEFF5"},
        {"@scrollThumb",dark?"#3E4556":"#C8CDD9"},
        {"@accent",dark?"#4DA3FF":"#0071E3"},
        {"@selection",dark?"#1B3554":"#E7F2FE"},
        {"@textSelectionInk",dark?"#0B1120":"#0F172A"},
        {"@textSelection",dark?"#38BDF8":"#7DD3FC"},
        {"@primaryHover",dark?"#3196FF":"#0077ED"},
        {"@primaryPressed",dark?"#0062CC":"#005BBF"},
        {"@primary",dark?"#0A84FF":"#0071E3"},
        {"@theme",dark?"dark":"light"}
    };
    for(const auto& [key,value]:colors)css.replace(key,value);
    return css;
}

void polishRoundedComboPopup(QComboBox* combo) {
    if (!combo) return;
    auto* view = new QListView(combo);
    view->setFrameShape(QFrame::NoFrame);
    view->setMouseTracking(true);
    view->setUniformItemSizes(true);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setAutoFillBackground(false);
    if (view->viewport()) {
        view->viewport()->setAutoFillBackground(false);
    }
    combo->setView(view);
    combo->setMaxVisibleItems(12);
    if (auto* container = view->window(); container && container != combo->window()) {
        container->setObjectName(QStringLiteral("comboPopupContainer"));
        container->setWindowFlags(container->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
        container->setAttribute(Qt::WA_TranslucentBackground, true);
        container->setStyleSheet(QStringLiteral("QWidget#comboPopupContainer { background: transparent; border: none; }"));
    }
}

void polishRoundedMenuPopup(QMenu* menu) {
    if (!menu) return;
    menu->setWindowFlags(menu->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    menu->setAttribute(Qt::WA_TranslucentBackground, true);
}
}
