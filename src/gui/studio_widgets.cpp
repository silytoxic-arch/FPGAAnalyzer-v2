#include "gui/studio_widgets.h"
#include <QAbstractItemView>
#include <QApplication>
#include <QFrame>
#include <QListView>
#include <QMenu>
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
HdlHighlighter::HdlHighlighter(QTextDocument* document):QSyntaxHighlighter(document){}
void HdlHighlighter::setDark(bool dark){dark_=dark;rehighlight();}
void HdlHighlighter::highlightBlock(const QString& text) {
    const auto mark=[&](const QRegularExpression& regex,const QColor& color){QTextCharFormat format;format.setForeground(color);auto matches=regex.globalMatch(text);while(matches.hasNext()){const auto match=matches.next();setFormat(match.capturedStart(),match.capturedLength(),format);}};
    static const QRegularExpression keyword(QStringLiteral(R"(\b(module|endmodule|input|output|inout|wire|reg|logic|always|always_ff|always_comb|always_latch|assign|begin|end|if|else|elsif|posedge|negedge|parameter|localparam|case|casex|casez|endcase|default|generate|endgenerate|function|endfunction|task|endtask|for|while|entity|architecture|signal|variable|constant|process|then|is|of|port|generic|component|library|use|when|others|downto|to|std_logic|std_logic_vector|rising_edge|falling_edge)\b)"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression number(QStringLiteral(R"(\b[0-9]+(?:'[sS]?[bBoOdDhH][a-fA-F0-9_xXzZ?]+)?)"));
    static const QRegularExpression string(QStringLiteral(R"("(?:\\.|[^"\\])*")"));
    static const QRegularExpression comment(QStringLiteral(R"(//[^\n]*|--[^\n]*)"));
    mark(keyword,QColor(dark_?"#C678DD":"#9B2393"));mark(number,QColor(dark_?"#61AFEF":"#1C00CF"));mark(string,QColor(dark_?"#E5C07B":"#C41A16"));mark(comment,QColor(dark_?"#7F8C98":"#5D6C79"));
    setCurrentBlockState(0);int at=previousBlockState()==1?0:text.indexOf("/*");
    while(at>=0){const auto end=text.indexOf("*/",at+2);const int length=end<0?text.size()-at:end-at+2;QTextCharFormat format;format.setForeground(QColor(dark_?"#98b7a0":"#65756a"));setFormat(at,length,format);if(end<0){setCurrentBlockState(1);break;}at=text.indexOf("/*",at+length);}
}
namespace {class Gutter final:public QWidget{public:explicit Gutter(SourceEditor* editor):QWidget(editor),editor_(editor){setObjectName("sourceGutter");}void paintEvent(QPaintEvent* e)override{editor_->paintGutter(e);}private:SourceEditor* editor_;};}
SourceEditor::SourceEditor(QWidget* parent):QPlainTextEdit(parent) {
    gutter_=new Gutter(this);highlighter_=new HdlHighlighter(document());
    connect(this,&QPlainTextEdit::blockCountChanged,this,[this]{setViewportMargins(gutterWidth(),0,0,0);});
    connect(this,&QPlainTextEdit::updateRequest,this,[this](const QRect& r,int dy){if(dy)gutter_->scroll(0,dy);else gutter_->update(0,r.y(),gutter_->width(),r.height());});
    connect(this,&QPlainTextEdit::cursorPositionChanged,this,[this]{highlightLine();});
    connect(this,&QPlainTextEdit::textChanged,this,[this]{highlightLine();});
    setViewportMargins(gutterWidth(),0,0,0);setTabStopDistance(fontMetrics().horizontalAdvance(' ')*4);
}
int SourceEditor::gutterWidth()const{return 30+fontMetrics().horizontalAdvance('9')*std::max(2,static_cast<int>(QString::number(blockCount()).size()));}
void SourceEditor::resizeEvent(QResizeEvent* event){QPlainTextEdit::resizeEvent(event);const auto r=contentsRect();gutter_->setGeometry(r.left(),r.top(),gutterWidth(),r.height());}
void SourceEditor::setDark(bool dark){dark_=dark;highlighter_->setDark(dark);gutter_->update();highlightLine();}
void SourceEditor::setDiagnostics(const QMap<int, int>& lineSeverities){diagnostics_=lineSeverities;gutter_->update();highlightLine();}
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
        QWidget { color: @ink; font-size: 13px; }
        QMainWindow, QWidget#workbench { background: @page; }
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
        QPlainTextEdit { color: @ink; background: @surface; border: 0; padding: 10px; selection-background-color: @selection; selection-color: @ink; }
        QPlainTextEdit#sourceEditor { font-family: "SF Mono", Menlo, "Cascadia Mono", Consolas, monospace; font-size: 12.5px; }
        QTreeWidget { background: transparent; color: @ink; border: 0; outline: 0; }
        QTreeWidget::item { padding: 6px 4px; border-radius: 6px; border: none; outline: none; }
        QTreeWidget::item:hover { background: @navHover; }
        QTreeWidget::item:selected { background: @selection; color: @accent; font-weight: 500; }
        QTreeWidget::branch { background: transparent; border: none; }
        QTreeWidget::branch:selected { background: transparent; border: none; }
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
        QFrame#ruleSetPopup { background: transparent; border: 0; }
        QFrame#ruleSetPopupCard { background: @surface; border: 1px solid @borderStrong; border-radius: 12px; }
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
        QCheckBox::indicator { width: 16px; height: 16px; }
        QScrollBar:vertical { background: transparent; width: 7px; margin: 2px 1px; }
        QScrollBar:horizontal { background: transparent; height: 7px; margin: 1px 2px; }
        QScrollBar::handle { background: @scrollThumb; border-radius: 3px; min-height: 28px; min-width: 28px; }
        QScrollBar::handle:hover { background: @secondary; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
    )");
    const QList<QPair<QString,QString>> colors={
        {"@page",dark?"#13151A":"#F4F5F8"},
        {"@sidebar",dark?"#191C23":"#ECEEF3"},
        {"@surface",dark?"#1E212A":"#FFFFFF"},
        {"@subtle",dark?"#252934":"#F5F6FA"},
        {"@navHover",dark?"#272C38":"#E4E7EF"},
        {"@ink",dark?"#F2F4F8":"#1A1D24"},
        {"@secondary",dark?"#97A0B3":"#5E6574"},
        {"@muted",dark?"#636B7E":"#9CA3B2"},
        {"@borderStrong",dark?"#434A5E":"#BFC6D4"},
        {"@border",dark?"#2E3342":"#DDE1EA"},
        {"@grid",dark?"#272C38":"#ECEFF5"},
        {"@scrollThumb",dark?"#3E4556":"#C8CDD9"},
        {"@accent",dark?"#4DA3FF":"#0071E3"},
        {"@selection",dark?"#1B3554":"#E7F2FE"},
        {"@primaryHover",dark?"#3196FF":"#0077ED"},
        {"@primaryPressed",dark?"#0062CC":"#005BBF"},
        {"@primary",dark?"#0A84FF":"#0071E3"}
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
