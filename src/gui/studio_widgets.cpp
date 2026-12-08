#include "gui/studio_widgets.h"
#include <QApplication>
#include <QFrame>
#include <QPushButton>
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
    popup_=new QFrame(this,Qt::Popup|Qt::FramelessWindowHint);
    popup_->setObjectName("ruleSetPopup");popup_->setAccessibleName(tr("选择规则集"));
    auto* layout=new QVBoxLayout(popup_);layout->setContentsMargins(6,6,6,6);layout->setSpacing(4);
    for(int i=0;i<2;++i) {
        auto* button=new QPushButton(popup_);button->setObjectName("ruleOption");button->setCheckable(true);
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
    const QColor border=hasFocus()||popup_->isVisible()?palette().color(QPalette::Highlight):QColor(dark?"#414147":"#d8d9df");
    painter.setPen(QPen(border,hasFocus()?1.7:1));painter.setBrush(QColor(dark?"#1c1c1e":"#ffffff"));painter.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1),9,9);
    painter.setOpacity(isEnabled()?1:.5);painter.setPen(palette().color(QPalette::Highlight));
    auto symbolFont=font();symbolFont.setPixelSize(19);painter.setFont(symbolFont);painter.drawText(QRect(11,0,30,height()),Qt::AlignCenter,currentIndex()==0?QStringLiteral("‹›"):QStringLiteral("⋈"));
    auto titleFont=font();titleFont.setPixelSize(12);titleFont.setWeight(QFont::DemiBold);painter.setFont(titleFont);painter.setPen(QColor(dark?"#f5f5f7":"#1d1d1f"));painter.drawText(QRect(49,6,width()-78,19),Qt::AlignVCenter,itemText(currentIndex()));
    auto detailFont=font();detailFont.setPixelSize(10);painter.setFont(detailFont);painter.setPen(QColor(dark?"#a9a9b2":"#62626a"));painter.drawText(QRect(49,25,width()-78,17),Qt::AlignVCenter,currentIndex()==0?QStringLiteral("Verilog / SystemVerilog"):QStringLiteral("VHDL"));
    QPainterPath arrow;const auto x=width()-21.0,y=height()/2.0;arrow.moveTo(x-4,y-2);arrow.lineTo(x,y+2);arrow.lineTo(x+4,y-2);painter.setPen(QPen(QColor(dark?"#f5f5f7":"#1d1d1f"),1.4));painter.drawPath(arrow);
}
HdlHighlighter::HdlHighlighter(QTextDocument* document):QSyntaxHighlighter(document){}
void HdlHighlighter::setDark(bool dark){dark_=dark;rehighlight();}
void HdlHighlighter::highlightBlock(const QString& text) {
    const auto mark=[&](const QRegularExpression& regex,const QColor& color){QTextCharFormat format;format.setForeground(color);auto matches=regex.globalMatch(text);while(matches.hasNext()){const auto match=matches.next();setFormat(match.capturedStart(),match.capturedLength(),format);}};
    static const QRegularExpression keyword(QStringLiteral(R"(\b(module|endmodule|input|output|inout|wire|reg|logic|always|always_ff|always_comb|always_latch|assign|begin|end|if|else|elsif|posedge|negedge|parameter|localparam|case|casex|casez|endcase|default|generate|endgenerate|function|endfunction|task|endtask|for|while|entity|architecture|signal|variable|constant|process|then|is|of|port|generic|component|library|use|when|others|downto|to|std_logic|std_logic_vector|rising_edge|falling_edge)\b)"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression number(QStringLiteral(R"(\b[0-9]+(?:'[sS]?[bBoOdDhH][a-fA-F0-9_xXzZ?]+)?)"));
    static const QRegularExpression string(QStringLiteral(R"("(?:\\.|[^"\\])*")"));
    static const QRegularExpression comment(QStringLiteral(R"(//[^\n]*|--[^\n]*)"));
    mark(keyword,QColor(dark_?"#d6a5f1":"#9250ae"));mark(number,QColor(dark_?"#72b7ff":"#0066cc"));mark(string,QColor(dark_?"#f6b19e":"#a33a33"));mark(comment,QColor(dark_?"#98b7a0":"#65756a"));
    setCurrentBlockState(0);int at=previousBlockState()==1?0:text.indexOf("/*");
    while(at>=0){const auto end=text.indexOf("*/",at+2);const int length=end<0?text.size()-at:end-at+2;QTextCharFormat format;format.setForeground(QColor(dark_?"#98b7a0":"#65756a"));setFormat(at,length,format);if(end<0){setCurrentBlockState(1);break;}at=text.indexOf("/*",at+length);}
}
namespace {class Gutter final:public QWidget{public:explicit Gutter(SourceEditor* editor):QWidget(editor),editor_(editor){setObjectName("sourceGutter");}void paintEvent(QPaintEvent* e)override{editor_->paintGutter(e);}private:SourceEditor* editor_;};}
SourceEditor::SourceEditor(QWidget* parent):QPlainTextEdit(parent) {
    gutter_=new Gutter(this);highlighter_=new HdlHighlighter(document());
    connect(this,&QPlainTextEdit::blockCountChanged,this,[this]{setViewportMargins(gutterWidth(),0,0,0);});
    connect(this,&QPlainTextEdit::updateRequest,this,[this](const QRect& r,int dy){if(dy)gutter_->scroll(0,dy);else gutter_->update(0,r.y(),gutter_->width(),r.height());});
    connect(this,&QPlainTextEdit::cursorPositionChanged,this,[this]{highlightLine();});
    setViewportMargins(gutterWidth(),0,0,0);setTabStopDistance(fontMetrics().horizontalAdvance(' ')*4);
}
int SourceEditor::gutterWidth()const{return 30+fontMetrics().horizontalAdvance('9')*std::max(2,static_cast<int>(QString::number(blockCount()).size()));}
void SourceEditor::resizeEvent(QResizeEvent* event){QPlainTextEdit::resizeEvent(event);const auto r=contentsRect();gutter_->setGeometry(r.left(),r.top(),gutterWidth(),r.height());}
void SourceEditor::setDark(bool dark){dark_=dark;highlighter_->setDark(dark);gutter_->update();highlightLine();}
void SourceEditor::setDiagnostics(const QMap<int, int>& lineSeverities){diagnostics_=lineSeverities;gutter_->update();highlightLine();}
void SourceEditor::highlightLine(){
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
    setExtraSelections(selections);
}
void SourceEditor::paintGutter(QPaintEvent* event){
    QPainter painter(gutter_);
    painter.setRenderHint(QPainter::Antialiasing,true);
    painter.fillRect(event->rect(),palette().color(QPalette::Base));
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
                const QColor dot=rank==1?QColor(dark_?"#ff7b89":"#dc2626")
                                :rank==2?QColor(dark_?"#fbbf24":"#d97706")
                                        :QColor(dark_?"#72b7ff":"#2563eb");
                painter.setPen(Qt::NoPen);
                painter.setBrush(dot);
                const int cy=top+fontMetrics().height()/2;
                painter.drawEllipse(QPointF(8.0, static_cast<qreal>(cy)), 3.5, 3.5);
            }
            painter.setPen(QColor(dark_?"#a9a9b2":"#62626a"));
            painter.drawText(14,top,gutter_->width()-22,fontMetrics().height(),Qt::AlignRight,QString::number(lineNo));
        }
        block=block.next();top=bottom;bottom=top+qRound(blockBoundingRect(block).height());++number;
    }
}

QString studioStyleSheet(bool dark) {
    QString css=QStringLiteral(R"(
        QWidget { color: @ink; font-size: 13px; }
        QMainWindow, QWidget#workbench { background: @page; }
        QWidget#navigation { background: @subtle; border-right: 1px solid @border; }
        QLabel#brandTitle { font-size: 16px; font-weight: 600; }
        QLabel#caption { color: @secondary; font-size: 11px; }
        QLabel#heading { font-size: 19px; font-weight: 600; }
        QLabel#metricValue { font-size: 23px; font-weight: 600; }
        QMenuBar { background: @surface; color: @ink; }
        QMenuBar::item:selected { background: @selection; }
        QHeaderView { background: @subtle; border: 0; }
        QTableCornerButton::section { background: @subtle; border: 0; }
        QComboBox { background: @surface; color: @ink; border: 1px solid @border; border-radius: 7px; padding: 7px 10px; }
        QComboBox::drop-down { border: 0; width: 22px; }
        QComboBox QAbstractItemView { background: @surface; color: @ink; selection-background-color: @selection; selection-color: @ink; }
        QStatusBar { background: @surface; color: @secondary; border-top: 1px solid @border; padding: 5px; font-size: 11px; }
        QPushButton { background: @surface; border: 1px solid @border; border-radius: 8px; padding: 8px 13px; min-height: 16px; }
        QPushButton:hover { background: @subtle; }
        QPushButton:pressed { background: @selection; }
        QPushButton:focus { border: 2px solid @accent; padding: 7px 12px; }
        QPushButton:disabled { color: @secondary; background: @subtle; }
        QPushButton#primary { color: white; background: @primary; border-color: @primary; }
        QPushButton#primary:hover { background: @primaryHover; }
        QPushButton#primary:disabled { color: @secondary; background: @subtle; border-color: @border; }
        QPushButton[nav="true"] { text-align: left; border: 0; background: transparent; padding: 10px 12px; color: @secondary; }
        QPushButton[nav="true"]:checked { background: @selection; color: @accent; font-weight: 600; }
        QPushButton[nav="true"]:hover { background: @surface; }
        QPushButton[filter="true"] { border: 0; padding: 6px 10px; background: transparent; color: @secondary; }
        QPushButton[filter="true"]:checked { background: @subtle; color: @ink; font-weight: 600; }
        QWidget#metricCard { background: @surface; border: 1px solid @border; border-radius: 10px; }
        QWidget#panel, QWidget#codePanel { background: @surface; border: 1px solid @border; border-radius: 10px; }
        QLabel#panelTitle { background: transparent; color: @secondary; font-size: 11px; font-weight: 600; }
        QFrame#tablePanel, QFrame#statisticsPanel { background: @surface; border: 1px solid @border; border-radius: 10px; }
        QLabel#tablePanelTitle, QWidget#statisticsTitleBar { background: @surface; border-bottom: 1px solid @border; }
        QLabel#notice { color: @secondary; background: transparent; font-size: 11px; padding: 8px; }
        QPlainTextEdit { color: @ink; background: @surface; border: 0; padding: 10px; selection-background-color: @selection; selection-color: @ink; }
        QPlainTextEdit#sourceEditor { font-family: "SF Mono", Menlo, "Cascadia Mono", Consolas, monospace; font-size: 13px; }
        QTreeWidget { background: transparent; color: @ink; border: 0; }
        QTreeWidget::item { padding: 7px 2px; border-radius: 5px; }
        QTreeWidget::item:selected { background: @selection; color: @accent; }
        QTableWidget { background: @surface; alternate-background-color: @subtle; color: @ink; border: 0; gridline-color: @border; selection-background-color: @selection; selection-color: @ink; }
        QTableWidget::item { padding: 5px 8px; border-bottom: 1px solid @border; }
        QHeaderView::section { background: @subtle; color: @secondary; border: 0; border-right: 1px solid @border; border-bottom: 1px solid @border; padding: 8px; font-size: 11px; font-weight: 500; }
        QLineEdit { background: @subtle; color: @ink; border: 1px solid @border; border-radius: 7px; padding: 7px 10px; min-height: 16px; selection-background-color: @selection; }
        QLineEdit:focus { border-color: @accent; }
        QMenu, QDialog, QFileDialog { background: @surface; color: @ink; }
        QMenu { border: 1px solid @border; padding: 5px; border-radius: 9px; }
        QMenu::item { padding: 8px 20px; border-radius: 5px; }
        QMenu::item:selected { background: @selection; color: @accent; }
        QFrame#ruleSetPopup { background: @surface; border: 1px solid @border; border-radius: 12px; }
        QPushButton#ruleOption { min-height: 62px; max-height: 62px; border: 0; border-radius: 8px; background: @surface; padding: 0; text-align: left; }
        QPushButton#ruleOption:hover, QPushButton#ruleOption:focus { background: @subtle; border: 1px solid @accent; }
        QPushButton#ruleOption:checked { background: @selection; }
        QPushButton#ruleOption QLabel { background: transparent; border: 0; }
        QLabel#ruleOptionTitle { font-size: 12px; font-weight: 600; }
        QLabel#ruleOptionSubtitle { font-size: 11px; color: @secondary; }
        QLabel#ruleOptionSymbol, QLabel#ruleOptionCheck { color: @accent; font-size: 18px; }
        QSplitter::handle { background: @border; }
        QSplitter::handle:hover { background: @accent; }
        QTabWidget::pane { background: @surface; border: 1px solid @border; border-radius: 8px; top: -1px; }
        QTabBar::tab { color: @secondary; background: @subtle; padding: 10px 16px; border-bottom: 2px solid transparent; }
        QTabBar::tab:selected { color: @ink; background: @surface; border-bottom-color: @accent; }
        QTabBar::tab:hover { background: @selection; }
        QCheckBox { spacing: 10px; padding: 8px 0; }
        QCheckBox::indicator { width: 16px; height: 16px; }
        QScrollBar:vertical { background: @surface; width: 8px; margin: 0; }
        QScrollBar:horizontal { background: @surface; height: 8px; margin: 0; }
        QScrollBar::handle { background: @border; border-radius: 4px; min-height: 24px; min-width: 24px; }
        QScrollBar::handle:hover { background: @secondary; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
    )");
    const QList<QPair<QString,QString>> colors={
        {"@page",dark?"#111113":"#f5f5f7"},{"@surface",dark?"#1c1c1e":"#ffffff"},{"@subtle",dark?"#242427":"#f1f2f5"},{"@ink",dark?"#f5f5f7":"#1d1d1f"},{"@secondary",dark?"#a9a9b2":"#62626a"},{"@border",dark?"#414147":"#d8d9df"},{"@accent",dark?"#72b7ff":"#0066cc"},{"@selection",dark?"#173653":"#eaf2ff"},{"@primaryHover",dark?"#167bdb":"#0058b5"},{"@primary",dark?"#0868c5":"#0066cc"}};
    for(const auto& [key,value]:colors)css.replace(key,value);
    return css;
}
}
