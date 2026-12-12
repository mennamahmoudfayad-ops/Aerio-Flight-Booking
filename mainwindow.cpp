#include "mainwindow.h"
#include "Itinerary.h"

#include <QButtonGroup>
#include <QCalendarWidget>
#include <QDate>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScroller>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyle>
#include <QTimeEdit>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <memory>
#include <utility>

namespace {

const QColor NAVY("#0B1C3A");
const QColor CORAL("#FE6949");
const QColor CREAM("#F6F2E9");
const QColor DIM_NAVY("#273D62");
const QColor DIM_CREAM("#E3DCCC");
const QColor BLUE_GREY("#9AA8C1");

void clearLayout(QLayout* l) {
    while (QLayoutItem* it = l->takeAt(0)) {
        if (QWidget* w = it->widget()) { w->hide(); w->deleteLater(); }
        else if (QLayout* sub = it->layout()) { clearLayout(sub); }      // the item IS the sub-layout (deleted once below)
        delete it;
    }
}

Date toDate(const QDate& d) { return Date(d.year(), d.month(), d.day()); }
QDate toQDate(const Date& d) { return QDate(d.y, d.m, d.d); }
QString qs(const std::string& s) { return QString::fromStdString(s); }
QString fmtDate(const Date& d) { return toQDate(d).toString("dd MMM yyyy"); }
Date todayDate() { return toDate(QDate::currentDate()); }

// Lets clicks pass through the labels/containers placed inside a clickable card.
void passClicks(QWidget* card) {
    for (QWidget* w : card->findChildren<QWidget*>()) w->setAttribute(Qt::WA_TransparentForMouseEvents);
}

// ---------------------------------------------------------------------------
//  Drawn icons (no image files needed)
// ---------------------------------------------------------------------------
QPixmap planePixmap(int size, const QColor& color) {            // paper plane
    const qreal dpr = 2.0;
    QPixmap pm(int(size * dpr), int(size * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    const qreal s = size;
    QPainterPath path;
    path.moveTo(0.96 * s, 0.04 * s);
    path.lineTo(0.05 * s, 0.43 * s);
    path.lineTo(0.38 * s, 0.56 * s);
    path.lineTo(0.55 * s, 0.95 * s);
    path.closeSubpath();
    p.drawPath(path);
    return pm;
}

QPixmap checkPixmap(int size, const QColor& color) {
    const qreal dpr = 2.0;
    QPixmap pm(int(size * dpr), int(size * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, size * 0.11, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath path;
    path.moveTo(0.20 * size, 0.52 * size);
    path.lineTo(0.43 * size, 0.74 * size);
    path.lineTo(0.80 * size, 0.28 * size);
    p.drawPath(path);
    return pm;
}

QIcon navIcon(const QString& kind, const QColor& c) {
    const qreal dpr = 2.0;
    QPixmap pm(int(48 * dpr), int(48 * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(c, 3.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    if (kind == "search") {
        p.drawEllipse(QPointF(21, 21), 12, 12);
        p.drawLine(QPointF(30, 30), QPointF(40, 40));
    } else if (kind == "hotel") {
        p.drawRoundedRect(QRectF(10, 7, 28, 34), 5, 5);
        p.drawLine(QPointF(20, 41), QPointF(20, 32));
        p.drawLine(QPointF(28, 41), QPointF(28, 32));
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRect(QRectF(16, 14, 5, 5));
        p.drawRect(QRectF(27, 14, 5, 5));
        p.drawRect(QRectF(16, 23, 5, 5));
        p.drawRect(QRectF(27, 23, 5, 5));
    } else if (kind == "ticket") {
        p.drawRoundedRect(QRectF(5, 12, 38, 24), 6, 6);
        p.drawLine(QPointF(18, 12), QPointF(18, 36));
    } else {                                                      // "admin" - dashboard squares
        p.drawRoundedRect(QRectF(8, 8, 14, 14), 3, 3);
        p.drawRoundedRect(QRectF(26, 8, 14, 14), 3, 3);
        p.drawRoundedRect(QRectF(8, 26, 14, 14), 3, 3);
        p.drawRoundedRect(QRectF(26, 26, 14, 14), 3, 3);
    }
    return QIcon(pm);
}

// ---------------------------------------------------------------------------
//  Custom painted widgets (they only paint, no signals -> no Q_OBJECT needed)
// ---------------------------------------------------------------------------
class StepBar : public QWidget {                 // 4 progress segments
public:
    StepBar(int current, int total, const QColor& done, const QColor& dim, QWidget* parent = nullptr)
        : QWidget(parent), cur_(current), total_(total), done_(done), dim_(dim) { setFixedHeight(8); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        const int gap = 10;
        const int seg = (width() - gap * (total_ - 1)) / total_;
        for (int i = 0; i < total_; ++i) {
            p.setBrush(i < cur_ ? done_ : dim_);
            p.drawRoundedRect(QRect(i * (seg + gap), 1, seg, 6), 3, 3);
        }
    }
private:
    int cur_, total_;
    QColor done_, dim_;
};

class OverlapHeader : public QWidget {           // navy header that ends in the middle of the route card
public:
    explicit OverlapHeader(QWidget* parent = nullptr) : QWidget(parent) {}
    void setCard(QWidget* c) { card_ = c; }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(NAVY);
        int h = card_ ? card_->geometry().top() + card_->height() / 2 : int(height() * 0.6);
        QPainterPath path;
        path.addRoundedRect(QRectF(0, -50, width(), h + 50), 40, 40);
        p.drawPath(path);
    }
private:
    QWidget* card_ = nullptr;
};

class ClickFrame : public QFrame {               // clickable card (callback instead of a signal)
public:
    explicit ClickFrame(QWidget* parent = nullptr) : QFrame(parent) { setCursor(Qt::PointingHandCursor); }
    std::function<void()> onClick;
protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) { pressed_ = true; mark(true); }
        QFrame::mousePressEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        const bool inside = rect().contains(e->pos());
        if (pressed_) {
            pressed_ = false;
            mark(false);
            if (inside && isEnabled() && onClick) onClick();
        }
        QFrame::mouseReleaseEvent(e);
    }
private:
    void mark(bool v) { setProperty("pressed", v); style()->unpolish(this); style()->polish(this); }
    bool pressed_ = false;
};

void setClick(QFrame* f, const std::function<void()>& fn) { static_cast<ClickFrame*>(f)->onClick = fn; }

class TicketCard : public ClickFrame {          // flight ticket: perforation + notches
public:
    TicketCard(bool highlight, int rightWidth, QWidget* parent = nullptr)
        : ClickFrame(parent), highlight_(highlight), rw_(rightWidth) {}
protected:
    void paintEvent(QPaintEvent* e) override {
        ClickFrame::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int x = width() - rw_;
        p.setPen(Qt::NoPen);
        p.setBrush(CREAM);
        p.drawEllipse(QPointF(x, 0), 11, 11);
        p.drawEllipse(QPointF(x, height()), 11, 11);
        QPen dash(QColor("#E6DDCB"), 2);
        dash.setStyle(Qt::CustomDashLine);
        dash.setDashPattern({3, 4});
        p.setPen(dash);
        p.drawLine(QPointF(x, 16), QPointF(x, height() - 16));
        if (highlight_) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(NAVY, 2.5));
            p.drawRoundedRect(QRectF(1.25, 1.25, width() - 2.5, height() - 2.5), 25, 25);
        }
    }
private:
    bool highlight_;
    int rw_;
};

class PassCard : public QWidget {                // boarding pass: white card + side notches + dashed line
public:
    explicit PassCard(QWidget* parent = nullptr) : QWidget(parent) {}
    void setTop(QWidget* t) { top_ = t; }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(Qt::white);
        p.setPen(QPen(QColor("#ECE9E3"), 1));
        p.drawRoundedRect(QRectF(0.5, 0.5, width() - 1, height() - 1), 28, 28);
        if (!top_) return;
        const int y = top_->geometry().bottom() + 1;
        p.setPen(Qt::NoPen);
        p.setBrush(CREAM);
        p.drawEllipse(QPointF(0, y), 12, 12);
        p.drawEllipse(QPointF(width(), y), 12, 12);
        QPen dash(QColor("#E6DDCB"), 2);
        dash.setStyle(Qt::CustomDashLine);
        dash.setDashPattern({3, 4});
        p.setPen(dash);
        p.drawLine(QPointF(22, y), QPointF(width() - 22, y));
    }
private:
    QWidget* top_ = nullptr;
};

class Barcode : public QWidget {                 // decorative barcode generated from the booking code
public:
    explicit Barcode(const QString& code, QWidget* parent = nullptr) : QWidget(parent), code_(code) {
        setFixedHeight(48);
        setMinimumWidth(110);
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setPen(Qt::NoPen);
        p.setBrush(NAVY);
        unsigned s = 2166136261u;
        for (QChar c : code_) { s ^= c.unicode(); s *= 16777619u; }
        int x = 0;
        while (x < width()) {
            s = s * 1664525u + 1013904223u;
            int bar = 2 + int((s >> 24) % 3);
            s = s * 1664525u + 1013904223u;
            int gap = 2 + int((s >> 24) % 3);
            p.drawRect(x, 0, qMin(bar, width() - x), height());
            x += bar + gap;
        }
    }
private:
    QString code_;
};

// ---------------------------------------------------------------------------
//  Stepper dialog: rows with  -  value  +  (passengers, nights, rooms ...)
// ---------------------------------------------------------------------------
struct StepRow { QString label; QString hint; int value; int minV; int maxV; };

bool stepperDialog(QWidget* parent, const QString& title, std::vector<StepRow>& rows,
                   const std::function<QString()>& validate) {
    QDialog dlg(parent);
    dlg.setObjectName("dlg");
    dlg.setWindowTitle(title);
    QVBoxLayout* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(22, 22, 22, 22);
    v->setSpacing(16);
    QLabel* t = new QLabel(title);
    t->setObjectName("h1");
    v->addWidget(t);

    std::vector<QLabel*> values(rows.size(), nullptr);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        QHBoxLayout* r = new QHBoxLayout;
        QVBoxLayout* txt = new QVBoxLayout;
        QLabel* l = new QLabel(rows[i].label);
        l->setObjectName("h3");
        txt->addWidget(l);
        if (!rows[i].hint.isEmpty()) {
            QLabel* h = new QLabel(rows[i].hint);
            h->setObjectName("muted");
            txt->addWidget(h);
        }
        r->addLayout(txt, 1);
        QPushButton* minus = new QPushButton(QString::fromUtf8("\u2212"));
        QPushButton* plus = new QPushButton("+");
        minus->setObjectName("stepBtn");
        plus->setObjectName("stepBtn");
        values[i] = new QLabel(QString::number(rows[i].value));
        values[i]->setObjectName("valueBig");
        values[i]->setAlignment(Qt::AlignCenter);
        values[i]->setMinimumWidth(36);
        r->addWidget(minus);
        r->addWidget(values[i]);
        r->addWidget(plus);
        v->addLayout(r);
        QObject::connect(minus, &QPushButton::clicked, &dlg, [&rows, &values, i]() {
            if (rows[i].value > rows[i].minV) values[i]->setText(QString::number(--rows[i].value));
        });
        QObject::connect(plus, &QPushButton::clicked, &dlg, [&rows, &values, i]() {
            if (rows[i].value < rows[i].maxV) values[i]->setText(QString::number(++rows[i].value));
        });
    }
    v->addStretch();
    QPushButton* ok = new QPushButton("Done");
    ok->setObjectName("cta");
    QPushButton* cancel = new QPushButton("Cancel");
    cancel->setObjectName("outline");
    v->addWidget(ok);
    v->addWidget(cancel);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.setMinimumWidth(qMin(parent->width(), 420));

    std::vector<StepRow> backup = rows;
    while (dlg.exec() == QDialog::Accepted) {
        QString err = validate ? validate() : QString();
        if (err.isEmpty()) return true;
        QMessageBox::warning(parent, "Aerio", err);
    }
    rows = backup;
    return false;
}

const char* STYLE = R"(
#app { background: #050D1F; }
#phone { background: #F6F2E9; }
QWidget#pageCream { background: #F6F2E9; }
QWidget#pageNavy  { background: #0B1C3A; }
QScrollArea { background: transparent; border: none; }
QWidget#navHolder { background: #F6F2E9; }
QWidget#navHolder[dark="true"] { background: #0B1C3A; }
QDialog#dlg { background: #F6F2E9; }

QLabel { color: #0B1C3A; font-size: 14px; background: transparent; }
QLabel#stepLabel      { color: #6B7280; font-size: 13px; font-weight: 700; }
QLabel#stepLabelLight { color: #9AA8C1; font-size: 13px; font-weight: 700; }
QLabel#title          { color: #0B1C3A; font-size: 34px; font-weight: 800; }
QLabel#titleLight     { color: white;   font-size: 38px; font-weight: 800; }
QLabel#subtitle       { color: #6B7280; font-size: 15px; }
QLabel#subtitleLight  { color: #9AA8C1; font-size: 15px; }
QLabel#h1       { color: #0B1C3A; font-size: 20px; font-weight: 800; }
QLabel#h2       { color: #0B1C3A; font-size: 16px; font-weight: 700; }
QLabel#h3       { color: #0B1C3A; font-size: 14px; font-weight: 700; }
QLabel#muted    { color: #6B7280; font-size: 13px; }
QLabel#field    { color: #6B7280; font-size: 12px; font-weight: 700; }
QLabel#codeBig  { color: #0B1C3A; font-size: 38px; font-weight: 800; }
QLabel#cityMuted{ color: #6B7280; font-size: 15px; }
QLabel#valueBig { color: #0B1C3A; font-size: 21px; font-weight: 800; }
QLabel#routeBig { color: #0B1C3A; font-size: 21px; font-weight: 800; }
QLabel#price    { color: #0B1C3A; font-size: 28px; font-weight: 800; }
QLabel#perPerson{ color: #6B7280; font-size: 12px; }
QLabel#seats    { color: #6B7280; font-size: 13px; font-weight: 700; }
QLabel#seatsLow { color: #B3261E; font-size: 13px; font-weight: 700; }
QLabel#transit  { color: #C2410C; font-size: 13px; font-weight: 700; }
QLabel#stars    { color: #F5A400; font-size: 14px; }
QLabel#pnrBig   { color: #0B1C3A; font-size: 24px; font-weight: 800; }
QLabel#priceCoral { color: #E5502F; font-size: 20px; font-weight: 800; }
QLabel#checkCircle { background: #FE6949; border-radius: 28px; }
QLabel#planeCircle { background: #FE6949; border-radius: 31px; }

QLabel#pillCoral { background: #FE6949; color: #0B1C3A; border-radius: 9px; padding: 4px 10px; font-size: 12px; font-weight: 800; }
QLabel#pillGreen { background: #D5EEDF; color: #1B7A47; border-radius: 12px; padding: 4px 12px; font-size: 13px; font-weight: 800; }
QLabel#pillRed   { background: #FBD9D5; color: #B3261E; border-radius: 12px; padding: 4px 12px; font-size: 13px; font-weight: 800; }
QLabel#pillAmber { background: #FFE9BF; color: #8A5A00; border-radius: 12px; padding: 4px 12px; font-size: 12px; font-weight: 800; }
QLabel#pillBlue  { background: #D7E2FE; color: #0B1C3A; border-radius: 12px; padding: 4px 12px; font-size: 12px; font-weight: 800; }
QLabel#pillNew   { background: #CCEEDD; color: #0F5A33; border-radius: 12px; padding: 4px 12px; font-size: 12px; font-weight: 800; }
QLabel#pillGray  { background: #ECE9E3; color: #4B5563; border-radius: 9px; padding: 4px 10px; font-size: 12px; font-weight: 800; }

QLabel#adminKicker { color: #FE6949; font-size: 14px; font-weight: 800; }
QLabel#adminTitle  { color: white; font-size: 38px; font-weight: 800; }
QLabel#adminLabel  { color: #9AA8C1; font-size: 13px; }
QLabel#adminValue  { color: white; font-size: 34px; font-weight: 800; }
QLabel#adminCoral  { color: #FE6949; font-size: 34px; font-weight: 800; }
QLabel#adminH      { color: white; font-size: 20px; font-weight: 800; }
QLabel#adminRow    { color: white; font-size: 16px; font-weight: 700; }

QFrame#card     { background: white; border: 1px solid #ECE9E3; border-radius: 26px; }
QFrame#cardDark { background: #122C52; border: 1px solid #1C3A68; border-radius: 24px; }
QFrame#planeCard { background: white; border: 1px solid #ECE9E3; border-top-left-radius: 90px; border-top-right-radius: 90px;
                   border-bottom-left-radius: 28px; border-bottom-right-radius: 28px; }
QFrame#bottomBar { background: #0B1C3A; border-top-left-radius: 30px; border-top-right-radius: 30px; }
QFrame#navPill   { background: #0B1C3A; border-radius: 30px; }
QFrame#navPill[dark="true"] { background: #122C52; }
QFrame#dash     { background: transparent; border: none; border-top: 2px dashed #E6DDCB; }
QFrame#dashDark { background: transparent; border: none; border-top: 1px solid #1E3963; }
QFrame#barTrack { background: #243B65; border-radius: 6px; }
QFrame#barFill  { background: #FE6949; border-radius: 6px; }

QFrame#ticket    { background: white; border: 1px solid #ECE9E3; border-radius: 26px; }
QFrame#ticket[pressed="true"] { background: #F3EFE6; }
QFrame#hotelCard { background: white; border: 1px solid #ECE9E3; border-radius: 26px; }
QFrame#hotelCard[pressed="true"] { background: #F3EFE6; }
QFrame#roomCard  { background: white; border: 2px solid #ECE9E3; border-radius: 22px; }
QFrame#roomCard[selected="true"] { border: 2px solid #0B1C3A; }
QFrame#roomCard:disabled { background: #EFEBE2; }
QFrame#fieldBtn  { background: white; border: 1px solid #E3DCCC; border-radius: 20px; }
QFrame#fieldBtn[pressed="true"] { background: #F3EFE6; }
QPushButton#circleBtn { background: #FE6949; border: none; border-radius: 31px; min-width: 62px; max-width: 62px; min-height: 62px; max-height: 62px; }

QPushButton#cta { background: #FE6949; color: #0B1C3A; border: none; border-radius: 24px; padding: 19px; font-size: 18px; font-weight: 800; }
QPushButton#cta:pressed { background: #EC5434; }
QPushButton#cta:disabled { background: #E3DCCC; color: #9A9484; }
QPushButton#outline { background: transparent; color: #0B1C3A; border: 2px solid #0B1C3A; border-radius: 24px; padding: 16px; font-size: 16px; font-weight: 700; }
QPushButton#outline:pressed { background: #ECE6D9; }
QPushButton#outlineDanger { background: transparent; color: #B3261E; border: 2px solid #0B1C3A; border-radius: 22px; padding: 14px; font-size: 16px; font-weight: 700; }
QPushButton#outlineDanger:pressed { background: #ECE6D9; }
QPushButton#chip { background: transparent; color: #0B1C3A; border: 2px solid #0B1C3A; border-radius: 24px; padding: 13px 4px; font-size: 14px; font-weight: 700; }
QPushButton#chip:checked { background: #0B1C3A; color: white; }
QPushButton#stepBtn { background: white; color: #0B1C3A; border: 2px solid #0B1C3A; border-radius: 20px;
                      min-width: 40px; max-width: 40px; min-height: 40px; max-height: 40px; font-size: 20px; font-weight: 800; }

QLineEdit, QSpinBox, QDoubleSpinBox, QTimeEdit {
    background: white; color: #0B1C3A; border: 1px solid #E3DCCC; border-radius: 18px; padding: 13px 14px; min-height: 22px; font-size: 15px; }
QLineEdit:focus, QSpinBox:focus { border: 2px solid #0B1C3A; }
QListWidget { background: white; border: 1px solid #ECE9E3; border-radius: 20px; padding: 6px; font-size: 15px; color: #0B1C3A; outline: none; }
QListWidget::item { padding: 13px 10px; border-radius: 12px; }
QListWidget::item:selected { background: #FFE6DE; color: #0B1C3A; }
QCalendarWidget QWidget { background: white; color: #0B1C3A; }
QCalendarWidget QToolButton { color: #0B1C3A; font-size: 16px; font-weight: 700; background: transparent; }
QCalendarWidget QAbstractItemView:enabled { color: #0B1C3A; selection-background-color: #FE6949; selection-color: #0B1C3A; }
QCalendarWidget QAbstractItemView:disabled { color: #BDB6A6; }

QToolButton#navBtn { background: transparent; color: #9AA8C1; border: none; padding: 9px 0 7px 0; font-size: 12px; font-weight: 700; }
QToolButton#navBtn:checked { color: #FE6949; }

QWidget#topBar { background: #F6F2E9; }
QWidget#topBar[dark="true"] { background: #0B1C3A; }
QPushButton#topBtn { background: transparent; color: #0B1C3A; border: none; padding: 8px 12px; font-size: 15px; font-weight: 700; }
QPushButton#topBtn:disabled { color: #BDB6A6; }
QWidget#topBar[dark="true"] QPushButton#topBtn { color: white; }
QWidget#topBar[dark="true"] QPushButton#topBtn:disabled { color: #4A5E80; }
)";

} // namespace

// ============================================================================
MainWindow::MainWindow(QWidget* parent)
    : QWidget(parent), network_(), system_(network_, todayDate()), hotels_(network_, todayDate()) {
    setObjectName("app");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(QString::fromUtf8(STYLE));
    setWindowTitle("Aerio");

    // The app lives in a phone-sized column. On a wide window the column stays centered (never stretched like a website).
    phone_ = new QWidget(this);
    phone_->setObjectName("phone");
    phone_->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout* pl = new QVBoxLayout(phone_);
    pl->setContentsMargins(0, 0, 0, 0);
    root_ = new QStackedWidget;
    pl->addWidget(root_);

    // default form values
    searchDate_ = system_.earliestDate();
    hotelDate_ = hotels_.earliestDate();
    fromIdx_ = network_.airportIndex("CAI");

    setupIntro();      // root_ page 0 (video)
    buildApp();        // root_ page 1 (the app)
}

void MainWindow::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    const int pw = qMin(width(), 460);
    phone_->setGeometry((width() - pw) / 2, 0, pw, height());
}

// ---------------------------------------------------------------------------
//  Intro: 3-second video, then the last frame stays 2 seconds, then the app opens.
// ---------------------------------------------------------------------------
void MainWindow::setupIntro() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(dir);
    QString path = dir + "/aerio_intro.mp4";
    QFile::remove(path);
    bool copied = QFile::copy(":/aerio_intro.mp4", path);
    if (copied) QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    videoWidget_ = new QVideoWidget;
    videoWidget_->setAspectRatioMode(Qt::KeepAspectRatioByExpanding);
    videoWidget_->setStyleSheet("background:#0B1C3A;");
    root_->addWidget(videoWidget_);                                           // index 0

    player_ = new QMediaPlayer(this);
    player_->setVideoOutput(videoWidget_);

    if (!copied) {                          // cannot play -> skip the intro
        QTimer::singleShot(0, this, [this]() { showApp(); });
        return;
    }

    // open the app as soon as the video ends (no waiting)
    connect(player_, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        if (player_->duration() > 0 && pos >= player_->duration() - 80) showApp();
    });
    connect(player_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
        if (st == QMediaPlayer::EndOfMedia) showApp();
    });
    connect(player_, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error, const QString&) { showApp(); });
    QTimer::singleShot(9000, this, [this]() { showApp(); });                  // safety net

    root_->setCurrentIndex(0);
    player_->setSource(QUrl::fromLocalFile(path));
    player_->play();
}

void MainWindow::showApp() {
    if (introDone_) return;
    introDone_ = true;
    if (player_) player_->stop();
    root_->setCurrentIndex(1);
}

// ---------------------------------------------------------------------------
//  App shell: pages + floating navigation pill (Search | Hotels | Bookings | Admin)
// ---------------------------------------------------------------------------
void MainWindow::buildApp() {
    QWidget* shell = new QWidget;
    QVBoxLayout* lay = new QVBoxLayout(shell);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    topBar_ = new QWidget;                                                    // Back / Next bar
    topBar_->setObjectName("topBar");
    topBar_->setAttribute(Qt::WA_StyledBackground, true);
    QHBoxLayout* tl = new QHBoxLayout(topBar_);
    tl->setContentsMargins(10, 6, 10, 2);
    backBtn_ = new QPushButton(QString::fromUtf8("\u2039  Back"));
    nextBtn_ = new QPushButton(QString::fromUtf8("Next  \u203A"));
    backBtn_->setObjectName("topBtn");
    nextBtn_->setObjectName("topBtn");
    backBtn_->setCursor(Qt::PointingHandCursor);
    nextBtn_->setCursor(Qt::PointingHandCursor);
    tl->addWidget(backBtn_);
    tl->addStretch();
    tl->addWidget(nextBtn_);
    lay->addWidget(topBar_);

    pages_ = new QStackedWidget;
    lay->addWidget(pages_, 1);

    navHolder_ = new QWidget;
    navHolder_->setObjectName("navHolder");
    navHolder_->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout* hl = new QVBoxLayout(navHolder_);
    hl->setContentsMargins(16, 8, 16, 14);
    navPill_ = new QFrame;
    navPill_->setObjectName("navPill");
    QHBoxLayout* nl = new QHBoxLayout(navPill_);
    nl->setContentsMargins(10, 6, 10, 6);
    nl->setSpacing(0);
    auto makeNav = [&](const QString& text) {
        QToolButton* b = new QToolButton;
        b->setObjectName("navBtn");
        b->setText(text);
        b->setCheckable(true);
        b->setAutoRaise(true);
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setIconSize(QSize(26, 26));
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        nl->addWidget(b, 1);
        return b;
    };
    navSearch_   = makeNav("Search");
    navHotels_   = makeNav("Hotels");
    navBookings_ = makeNav("Bookings");
    navAdmin_    = makeNav("Admin");
    hl->addWidget(navPill_);
    lay->addWidget(navHolder_);
    root_->addWidget(shell);                                                   // index 1

    buildSearchPage();       // Page 0
    buildRoutesPage();       // Page 1
    buildSeatPage();         // Page 2
    buildBookedPage();       // Page 3
    buildBookingsPage();     // Page 4
    buildAdminPage();        // Page 5
    buildHotelsPage();       // Page 6
    buildHotelDetailPage();  // Page 7
    buildHotelDonePage();    // Page 8

    connect(navSearch_, &QToolButton::clicked, this, [this]() { pages_->setCurrentIndex(PSearch); });
    connect(navHotels_, &QToolButton::clicked, this, [this]() { pages_->setCurrentIndex(PHotels); });
    connect(navBookings_, &QToolButton::clicked, this, [this]() { buildBookingsPage(); pages_->setCurrentIndex(PBookings); });
    connect(navAdmin_, &QToolButton::clicked, this, [this]() { buildAdminPage(); pages_->setCurrentIndex(PAdmin); });
    connect(backBtn_, &QPushButton::clicked, this, [this]() { goBack(); });
    connect(nextBtn_, &QPushButton::clicked, this, [this]() { goForward(); });
    connect(pages_, &QStackedWidget::currentChanged, this, [this](int idx) {
        if (!navigating_ && idx != lastPage_) {                              // a new page: remember where we came from
            backStack_.push_back(lastPage_);
            forwardStack_.clear();
            if (backStack_.size() > 40) backStack_.erase(backStack_.begin());
        }
        lastPage_ = idx;
        updateNav();
        updateTopBar();
    });
    updateNav();
    updateTopBar();
}

// Back / Next work like a browser: they walk through the pages the user visited.
void MainWindow::goBack() {
    if (backStack_.empty()) return;
    const int target = backStack_.back();
    backStack_.pop_back();
    forwardStack_.push_back(pages_->currentIndex());
    navigating_ = true;
    refreshPage(target);
    pages_->setCurrentIndex(target);
    navigating_ = false;
    updateTopBar();
}

void MainWindow::goForward() {
    if (forwardStack_.empty()) return;
    const int target = forwardStack_.back();
    forwardStack_.pop_back();
    backStack_.push_back(pages_->currentIndex());
    navigating_ = true;
    refreshPage(target);
    pages_->setCurrentIndex(target);
    navigating_ = false;
    updateTopBar();
}

// Pages that show live data are rebuilt when the user comes back to them.
void MainWindow::refreshPage(int page) {
    switch (page) {
    case PRoutes:   if (!options_.empty()) buildRoutesPage(); break;
    case PSeats:    if (!chosen_.flights.empty()) { selectedSeats_.clear(); buildSeatPage(); } break;
    case PBookings: buildBookingsPage(); break;
    case PAdmin:    buildAdminPage(); break;
    default: break;
    }
}

void MainWindow::updateTopBar() {
    backBtn_->setEnabled(!backStack_.empty());
    nextBtn_->setEnabled(!forwardStack_.empty());
}

void MainWindow::updateNav() {
    const int p = pages_->currentIndex();
    const bool hotel = (p == PHotels || p == PHotelDetail || p == PHotelDone);
    const bool dark = (p == PAdmin);
    const bool tabs[4] = {!hotel && p != PBookings && p != PAdmin, hotel, p == PBookings, p == PAdmin};
    QToolButton* btns[4] = {navSearch_, navHotels_, navBookings_, navAdmin_};
    const char* kinds[4] = {"search", "hotel", "ticket", "admin"};
    for (int i = 0; i < 4; ++i) {
        btns[i]->setChecked(tabs[i]);
        btns[i]->setIcon(navIcon(kinds[i], tabs[i] ? CORAL : BLUE_GREY));
    }
    navHolder_->setProperty("dark", dark);
    navPill_->setProperty("dark", dark);
    topBar_->setProperty("dark", p == PAdmin || p == PSearch);                // navy pages -> navy bar
    for (QWidget* w : {static_cast<QWidget*>(navHolder_), static_cast<QWidget*>(navPill_), static_cast<QWidget*>(topBar_),
                       static_cast<QWidget*>(backBtn_), static_cast<QWidget*>(nextBtn_)}) {
        w->style()->unpolish(w);
        w->style()->polish(w);
        w->update();
    }
}

QScrollArea* MainWindow::makeScroll(QWidget* content) {
    QScrollArea* area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(content);
    QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
    return area;
}

// A scrollable page; returns the layout of its content.
QVBoxLayout* MainWindow::createPage(bool dark) {
    QWidget* content = new QWidget;
    content->setObjectName(dark ? "pageNavy" : "pageCream");
    content->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout* lay = new QVBoxLayout(content);
    lay->setContentsMargins(22, 30, 22, 24);
    lay->setSpacing(14);
    pages_->addWidget(makeScroll(content));
    return lay;
}

void MainWindow::keyPressEvent(QKeyEvent* e) {                                // Android Back button
    if ((e->key() == Qt::Key_Back || e->key() == Qt::Key_Escape) && root_->currentIndex() == 1) {
        int p = pages_->currentIndex();
        if (p == PRoutes)      { pages_->setCurrentIndex(PSearch); return; }
        if (p == PSeats)       { pages_->setCurrentIndex(PRoutes); return; }
        if (p == PHotelDetail) { pages_->setCurrentIndex(PHotels); return; }
        if (p == PHotelDone)   { pages_->setCurrentIndex(PHotels); return; }
        if (p != PSearch)      { pages_->setCurrentIndex(PSearch); return; }
    }
    QWidget::keyPressEvent(e);
}

// ---------------------------------------------------------------------------
//  Small UI helpers
// ---------------------------------------------------------------------------
QLabel* MainWindow::makeLabel(const QString& text, const char* objectName) {
    QLabel* l = new QLabel(text);
    l->setWordWrap(true);
    if (objectName) l->setObjectName(objectName);
    return l;
}

QLabel* MainWindow::makeCaps(const QString& text, const char* objectName) {   // spaced capital letters
    QLabel* l = new QLabel(text);
    l->setObjectName(objectName);
    QFont f = l->font();
    f.setLetterSpacing(QFont::AbsoluteSpacing, 1.3);
    l->setFont(f);
    return l;
}

QLabel* MainWindow::makePill(const QString& text, const char* kind) {
    QLabel* l = new QLabel(text);
    l->setObjectName(kind);
    l->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    return l;
}

QFrame* MainWindow::makeDash(bool dark) {
    QFrame* f = new QFrame;
    f->setObjectName(dark ? "dashDark" : "dash");
    f->setFixedHeight(dark ? 1 : 2);
    return f;
}

QPushButton* MainWindow::makeButton(const QString& text, const char* objectName) {
    QPushButton* b = new QPushButton(text);
    b->setObjectName(objectName);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QFrame* MainWindow::makeFieldButton(const QString& caption, QLabel*& valueLabel, const QString& value) {
    ClickFrame* b = new ClickFrame;
    b->setObjectName("fieldBtn");
    QVBoxLayout* v = new QVBoxLayout(b);
    v->setContentsMargins(18, 12, 18, 12);
    v->setSpacing(2);
    v->addWidget(makeCaps(caption, "field"));
    valueLabel = makeLabel(value, "h2");
    v->addWidget(valueLabel);
    passClicks(b);
    return b;
}

void MainWindow::addShadow(QWidget* w, int blur, int dy) {
    QGraphicsDropShadowEffect* fx = new QGraphicsDropShadowEffect(w);
    fx->setBlurRadius(blur);
    fx->setOffset(0, dy);
    fx->setColor(QColor(11, 28, 58, 34));
    w->setGraphicsEffect(fx);
}

QFrame* MainWindow::makeCard(QVBoxLayout*& inner, const char* objectName) {
    QFrame* card = new QFrame;
    card->setObjectName(objectName);
    inner = new QVBoxLayout(card);
    inner->setContentsMargins(20, 18, 20, 18);
    inner->setSpacing(8);
    if (QString(objectName) == "card") addShadow(card);
    return card;
}

void MainWindow::warn(const QString& text) { QMessageBox::warning(this, "Aerio", text); }
void MainWindow::info(const QString& text) { QMessageBox::information(this, "Aerio", text); }

void MainWindow::pageHeader(QVBoxLayout* lay, int step, const QString& title, const QString& subtitle, bool dark) {
    if (step > 0) {
        lay->addWidget(makeCaps(QString("STEP %1 OF 4").arg(step), dark ? "stepLabelLight" : "stepLabel"));
        lay->addWidget(new StepBar(step, 4, dark ? CORAL : NAVY, dark ? DIM_NAVY : DIM_CREAM));
        lay->addSpacing(6);
    }
    lay->addWidget(makeLabel(title, dark ? "titleLight" : "title"));
    if (!subtitle.isEmpty()) lay->addWidget(makeLabel(subtitle, dark ? "subtitleLight" : "subtitle"));
}

QString MainWindow::routeText(const RouteOption& r) const {
    QStringList codes;
    for (const std::string& c : network_.routeCodes(r)) codes << qs(c);
    return codes.join(QString::fromUtf8(" \u2192 "));
}

QString MainWindow::timeText(const RouteOption& r) const {
    std::vector<LegTime> legs = legTimes(network_, r);
    return QString("%1 \u2192 %2").arg(qs(formatClock(legs.front().depAbs)), qs(clockWithDay(legs.back().arrAbs)));
}

// "via Istanbul (IST)" / "via Doha (DOH) and Hong Kong (HKG)"
QString MainWindow::viaText(const RouteOption& r) const {
    QStringList parts;
    std::vector<LegTime> legs = legTimes(network_, r);
    for (std::size_t i = 0; i + 1 < legs.size(); ++i) {
        const Airport& a = network_.airport(network_.flight(legs[i].flightIdx).to);
        parts << QString("%1 (%2)").arg(qs(a.city), qs(a.code));
    }
    return parts.isEmpty() ? QString("Nonstop") : QString("via ") + parts.join(" and ");
}

// "Istanbul (IST) 2h 00m" for every transit airport
QString MainWindow::transitText(const RouteOption& r) const {
    QStringList parts;
    std::vector<LegTime> legs = legTimes(network_, r);
    for (std::size_t i = 0; i + 1 < legs.size(); ++i) {
        const Airport& a = network_.airport(network_.flight(legs[i].flightIdx).to);
        parts << QString("%1 (%2) \u00b7 %3").arg(qs(a.city), qs(a.code), qs(formatDuration(legs[i].transitAfter)));
    }
    return parts.join("   |   ");
}

QString MainWindow::passengersText(int adults, int children) const {
    QString s = QString("%1 Adult%2").arg(adults).arg(adults == 1 ? "" : "s");
    if (children) s += QString(", %1 Child%2").arg(children).arg(children == 1 ? "" : "ren");
    return s;
}

QString MainWindow::money(double v) const { return "$" + QLocale(QLocale::English).toString(v, 'f', 0); }
QString MainWindow::starsText(int stars) const { return QString(stars, QChar(0x2605)); }

// Flights of a route with times, then the transit (layover) between flights.
void MainWindow::addItinerary(QVBoxLayout* lay, const RouteOption& r, const Date& date) {
    std::vector<LegTime> legs = legTimes(network_, r);
    for (std::size_t i = 0; i < legs.size(); ++i) {
        const Flight& f = network_.flight(legs[i].flightIdx);
        const Airport& a = network_.airport(f.from);
        const Airport& b = network_.airport(f.to);

        QHBoxLayout* row = new QHBoxLayout;
        row->addWidget(makePill(qs(f.id), "pillGray"));
        row->addWidget(makeLabel(QString("%1 %2  \u2192  %3 %4")
                                     .arg(qs(a.code), qs(formatClock(legs[i].depAbs)), qs(b.code), qs(clockWithDay(legs[i].arrAbs))), "h3"), 1);
        lay->addLayout(row);
        lay->addWidget(makeLabel(QString("%1 \u2192 %2  \u00b7  %3  \u00b7  %4")
                                     .arg(qs(a.city), qs(b.city), qs(formatDuration(f.durationMin)),
                                          toQDate(date.addDays(legs[i].depAbs / 1440)).toString("ddd dd MMM")), "muted"));
        if (legs[i].transitAfter > 0) {
            QHBoxLayout* tr = new QHBoxLayout;
            tr->addWidget(makePill(QString::fromUtf8("\u23F1 Transit in %1 (%2) \u00b7 %3")
                                       .arg(qs(b.city), qs(b.code), qs(formatDuration(legs[i].transitAfter))), "pillAmber"));
            tr->addStretch();
            lay->addLayout(tr);
        }
    }
}

// ---------------------------------------------------------------------------
//  Pickers: airport list with search, calendar
// ---------------------------------------------------------------------------
int MainWindow::pickAirport(const QString& title, int current) {
    QDialog dlg(this);
    dlg.setObjectName("dlg");
    dlg.setWindowTitle(title);
    QVBoxLayout* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(20, 20, 20, 20);
    v->setSpacing(12);
    v->addWidget(makeLabel(title, "h1"));
    QLineEdit* search = new QLineEdit;
    search->setPlaceholderText("Search city, airport or code");
    search->setClearButtonEnabled(true);
    v->addWidget(search);
    QListWidget* list = new QListWidget;
    v->addWidget(list, 1);
    for (int i = 0; i < network_.airportCount(); ++i) {
        const Airport& a = network_.airport(i);
        QListWidgetItem* it = new QListWidgetItem(QString("%1  \u00b7  %2 \u2014 %3, %4").arg(qs(a.code), qs(a.city), qs(a.name), qs(a.country)));
        it->setData(Qt::UserRole, i);
        list->addItem(it);
        if (i == current) list->setCurrentItem(it);
    }
    connect(search, &QLineEdit::textChanged, &dlg, [list](const QString& t) {
        for (int r = 0; r < list->count(); ++r) list->item(r)->setHidden(!list->item(r)->text().contains(t.trimmed(), Qt::CaseInsensitive));
    });
    int result = -1;
    connect(list, &QListWidget::itemClicked, &dlg, [&result, &dlg](QListWidgetItem* it) {
        result = it->data(Qt::UserRole).toInt();
        dlg.accept();
    });
    dlg.setMinimumSize(qMin(width(), 440), qMin(height(), 640));
    dlg.exec();
    return result;
}

bool MainWindow::pickDate(const QString& title, const Date& minD, const Date& maxD, Date& value) {
    QDialog dlg(this);
    dlg.setObjectName("dlg");
    dlg.setWindowTitle(title);
    QVBoxLayout* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(20, 20, 20, 20);
    v->setSpacing(14);
    v->addWidget(makeLabel(title, "h1"));
    QCalendarWidget* cal = new QCalendarWidget;
    cal->setMinimumDate(toQDate(minD));                      // never a past date
    cal->setMaximumDate(toQDate(maxD));
    cal->setSelectedDate(toQDate(value));
    cal->setGridVisible(false);
    cal->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    cal->setHorizontalHeaderFormat(QCalendarWidget::ShortDayNames);
    v->addWidget(cal, 1);
    QPushButton* ok = makeButton("Done", "cta");
    QPushButton* cancel = makeButton("Cancel", "outline");
    v->addWidget(ok);
    v->addWidget(cancel);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.setMinimumWidth(qMin(width(), 440));
    if (dlg.exec() != QDialog::Accepted) return false;
    value = toDate(cal->selectedDate());
    return true;
}

// ===========================================================================
//  PAGE 0 - Where to?   (step 1 of 4)  - navy header + route card
// ===========================================================================
void MainWindow::buildSearchPage() {
    searchLayout_ = createPage();
    searchLayout_->setContentsMargins(0, 0, 0, 24);
    searchLayout_->setSpacing(0);

    // --- hero: navy background that ends in the middle of the card ---
    OverlapHeader* hero = new OverlapHeader;
    QVBoxLayout* hv = new QVBoxLayout(hero);
    hv->setContentsMargins(22, 34, 22, 0);
    hv->setSpacing(10);
    hv->addWidget(makeCaps("STEP 1 OF 4", "stepLabelLight"));
    hv->addWidget(new StepBar(1, 4, CORAL, DIM_NAVY));
    hv->addSpacing(6);
    hv->addWidget(makeLabel("Where to?", "titleLight"));
    hv->addSpacing(16);

    QVBoxLayout* cv;
    QFrame* card = makeCard(cv);
    cv->setContentsMargins(22, 22, 22, 18);
    cv->setSpacing(14);
    addShadow(card, 30, 10);

    QHBoxLayout* route = new QHBoxLayout;
    route->setSpacing(6);
    auto airportBlock = [&](QLabel*& code, QLabel*& city, bool right) {
        ClickFrame* b = new ClickFrame;
        b->setObjectName("flatBlock");
        QVBoxLayout* bv = new QVBoxLayout(b);
        bv->setContentsMargins(0, 0, 0, 0);
        bv->setSpacing(0);
        code = makeLabel("", "codeBig");
        city = makeLabel("", "cityMuted");
        if (right) { code->setAlignment(Qt::AlignRight); city->setAlignment(Qt::AlignRight); }
        bv->addWidget(code);
        bv->addWidget(city);
        passClicks(b);
        return b;
    };
    QFrame* fromBtn = airportBlock(fromCode_, fromCity_, false);
    QFrame* toBtn = airportBlock(toCode_, toCity_, true);
    QPushButton* swap = new QPushButton;
    swap->setObjectName("circleBtn");
    swap->setCursor(Qt::PointingHandCursor);
    swap->setIcon(QIcon(planePixmap(26, NAVY)));
    swap->setIconSize(QSize(26, 26));
    route->addWidget(fromBtn, 1);
    route->addWidget(swap);
    route->addWidget(toBtn, 1);
    cv->addLayout(route);
    cv->addWidget(makeDash());

    QHBoxLayout* meta = new QHBoxLayout;
    auto metaBlock = [&](const QString& caption, QLabel*& value) {
        ClickFrame* b = new ClickFrame;
        b->setObjectName("flatBlock");
        QVBoxLayout* bv = new QVBoxLayout(b);
        bv->setContentsMargins(0, 0, 0, 0);
        bv->setSpacing(2);
        bv->addWidget(makeLabel(caption, "muted"));
        value = makeLabel("", "valueBig");
        bv->addWidget(value);
        passClicks(b);
        return b;
    };
    QFrame* dateBtn = metaBlock("Date", dateValue_);
    QFrame* paxBtn = metaBlock("Passengers", paxValue_);
    meta->addWidget(dateBtn, 1);
    meta->addWidget(paxBtn, 1);
    cv->addLayout(meta);
    hv->addWidget(card);
    hero->setCard(card);
    searchLayout_->addWidget(hero);

    // --- body ---
    QWidget* body = new QWidget;
    QVBoxLayout* bl = new QVBoxLayout(body);
    bl->setContentsMargins(22, 20, 22, 0);
    bl->setSpacing(14);
    bl->addWidget(makeLabel("What matters most?", "h1"));
    QHBoxLayout* chips = new QHBoxLayout;
    chips->setSpacing(10);
    priorityGroup_ = new QButtonGroup(this);
    priorityGroup_->setExclusive(true);
    const char* names[] = {"Cheapest", "Fastest", "Fewest stops"};
    for (int i = 0; i < 3; ++i) {
        QPushButton* chip = makeButton(names[i], "chip");
        chip->setCheckable(true);
        priorityGroup_->addButton(chip, i);          // 0 Cheapest, 1 Fastest, 2 Fewest stops
        chips->addWidget(chip, 1);
        if (i == 0) chip->setChecked(true);
    }
    bl->addLayout(chips);
    bl->addWidget(makeLabel(QString("Flights can be booked from %1 to %2. When there is no direct flight, we find the best route with a transit airport.")
                                .arg(fmtDate(system_.earliestDate()), fmtDate(system_.latestDate())), "muted"));
    bl->addStretch();
    QPushButton* find = makeButton("Search flights", "cta");
    bl->addWidget(find);
    searchLayout_->addWidget(body, 1);

    // --- actions ---
    setClick(fromBtn, [this]() {
        int i = pickAirport("Flying from", fromIdx_);
        if (i >= 0) { fromIdx_ = i; refreshSearchCard(); }
    });
    setClick(toBtn, [this]() {
        int i = pickAirport("Flying to", toIdx_);
        if (i >= 0) { toIdx_ = i; refreshSearchCard(); }
    });
    connect(swap, &QPushButton::clicked, this, [this]() { std::swap(fromIdx_, toIdx_); refreshSearchCard(); });
    setClick(dateBtn, [this]() {
        if (pickDate("Departure date", system_.earliestDate(), system_.latestDate(), searchDate_)) refreshSearchCard();
    });
    setClick(paxBtn, [this]() {
        std::vector<StepRow> rows = {{"Adults", "12 years and older", adults_, 1, MAX_PASSENGERS},
                                     {"Children", "2 to 11 years - pay 75% of the fare", children_, 0, MAX_PASSENGERS - 1}};
        bool ok = stepperDialog(this, "Passengers", rows, [&rows]() {
            return rows[0].value + rows[1].value > MAX_PASSENGERS ? QString("You can book up to 9 passengers at once.") : QString();
        });
        if (ok) { adults_ = rows[0].value; children_ = rows[1].value; refreshSearchCard(); }
    });
    connect(find, &QPushButton::clicked, this, [this]() { onFindRoutes(); });
    refreshSearchCard();
}

void MainWindow::refreshSearchCard() {
    auto set = [&](QLabel* code, QLabel* city, int idx, const QString& placeholder) {
        if (idx >= 0) { code->setText(qs(network_.airport(idx).code)); city->setText(qs(network_.airport(idx).city)); }
        else { code->setText(QString::fromUtf8("\u2014")); city->setText(placeholder); }
    };
    set(fromCode_, fromCity_, fromIdx_, "Choose origin");
    set(toCode_, toCity_, toIdx_, "Choose destination");
    dateValue_->setText(fmtDate(searchDate_));
    paxValue_->setText(passengersText(adults_, children_));
}

void MainWindow::onFindRoutes() {
    if (fromIdx_ < 0 || toIdx_ < 0) { warn("Please choose the departure and arrival airports."); return; }
    if (fromIdx_ == toIdx_)         { warn("Departure and arrival airports must be different."); return; }
    if (!system_.isDateAllowed(searchDate_)) {
        warn(QString("Please choose a date between %1 and %2.").arg(fmtDate(system_.earliestDate()), fmtDate(system_.latestDate())));
        return;
    }
    if (adults_ < 1) { warn("At least one adult is required."); return; }
    if (adults_ + children_ > MAX_PASSENGERS) { warn("You can book up to 9 passengers at once."); return; }

    Priority pr = Priority::Cheapest;
    if (priorityGroup_->checkedId() == 1) pr = Priority::Fastest;
    else if (priorityGroup_->checkedId() == 2) pr = Priority::FewestStops;

    options_ = network_.findRoutes(fromIdx_, toIdx_, pr);                      // Dijkstra + BFS
    if (options_.empty()) { warn("No routes were found for this trip."); return; }

    travelDate_ = searchDate_;
    pax_.clear();
    for (int i = 0; i < adults_; ++i)   { Passenger q; q.child = false; pax_.push_back(q); }
    for (int i = 0; i < children_; ++i) { Passenger q; q.child = true; q.age = 7; pax_.push_back(q); }

    buildRoutesPage();
    pages_->setCurrentIndex(PRoutes);
}

// ===========================================================================
//  PAGE 1 - Choose a flight   (step 2 of 4)  - ticket cards
// ===========================================================================
void MainWindow::buildRoutesPage() {
    if (!routesLayout_) routesLayout_ = createPage();
    clearLayout(routesLayout_);

    QString sub;
    if (!options_.empty()) {
        const Flight& f0 = network_.flight(options_[0].flights[0]);
        const Flight& fl = network_.flight(options_[0].flights.back());
        sub = QString("%1 \u2192 %2  \u00b7  %3  \u00b7  %4")
                  .arg(qs(network_.airport(f0.from).code), qs(network_.airport(fl.to).code), fmtDate(travelDate_),
                       passengersText(adults_, children_).toLower());
    }
    pageHeader(routesLayout_, 2, "Choose a flight", sub);
    routesLayout_->addSpacing(4);
    if (options_.empty()) { routesLayout_->addWidget(makeLabel("Search for a trip first.", "muted")); routesLayout_->addStretch(); return; }

    // --- nonstop (all at once) or with transit: which one is cheaper and which one is faster ---
    {
        const RouteOption* direct = nullptr;      // nonstop flight
        const RouteOption* viaCheap = nullptr;    // cheapest route with transit
        const RouteOption* viaFast = nullptr;     // fastest route with transit
        const RouteOption* cheapest = nullptr;
        const RouteOption* fastest = nullptr;
        for (const RouteOption& o : options_) {
            if (!cheapest || o.adultFare < cheapest->adultFare) cheapest = &o;
            if (!fastest || o.totalMinutes < fastest->totalMinutes) fastest = &o;
            if (o.stops == 0) { direct = &o; continue; }
            if (!viaCheap || o.adultFare < viaCheap->adultFare) viaCheap = &o;
            if (!viaFast || o.totalMinutes < viaFast->totalMinutes) viaFast = &o;
        }
        QVBoxLayout* cv;
        QFrame* cmp = makeCard(cv);
        cv->setSpacing(10);
        cv->addWidget(makeLabel("Nonstop or with transit?", "h1"));
        if (direct && viaCheap && viaFast) {
            QHBoxLayout* cols = new QHBoxLayout;
            cols->setSpacing(14);
            auto column = [&](const QString& caption, const QString& price, const QString& detail) {
                QVBoxLayout* c = new QVBoxLayout;
                c->setSpacing(2);
                c->addWidget(makeCaps(caption, "field"));
                c->addWidget(makeLabel(price, "price"));
                c->addWidget(makeLabel(detail, "muted"));
                cols->addLayout(c, 1);
            };
            column("ALL AT ONCE", money(direct->adultFare), QString("Nonstop \u00b7 %1").arg(qs(formatDuration(direct->totalMinutes))));
            column("WITH TRANSIT", money(viaCheap->adultFare), QString("As fast as %1").arg(qs(formatDuration(viaFast->totalMinutes))));
            cv->addLayout(cols);

            const bool cheaperDirect = direct->adultFare <= viaCheap->adultFare;
            const double dp = qAbs(direct->adultFare - viaCheap->adultFare);
            const bool fasterDirect = direct->totalMinutes <= viaFast->totalMinutes;
            const int dm = qAbs(direct->totalMinutes - viaFast->totalMinutes);
            QHBoxLayout* r1 = new QHBoxLayout;
            r1->addWidget(makePill(dp < 0.5 ? QString("SAME PRICE")
                                            : QString("CHEAPER: %1 (%2 less)").arg(QString(cheaperDirect ? "Nonstop" : "Transit"), money(dp)), "pillGreen"));
            r1->addStretch();
            cv->addLayout(r1);
            QHBoxLayout* r2 = new QHBoxLayout;
            r2->addWidget(makePill(dm == 0 ? QString("SAME TIME")
                                           : QString("FASTER: %1 (%2 less)").arg(QString(fasterDirect ? "Nonstop" : "Transit"), qs(formatDuration(dm))), "pillBlue"));
            r2->addStretch();
            cv->addLayout(r2);
        } else if (!direct && cheapest && fastest) {
            cv->addWidget(makeLabel("There is no nonstop flight on this route, so you travel with a transit airport.", "muted"));
            QHBoxLayout* r1 = new QHBoxLayout;
            r1->addWidget(makePill(QString("CHEAPEST: %1 \u00b7 %2").arg(routeText(*cheapest), money(cheapest->adultFare)), "pillGreen"));
            r1->addStretch();
            cv->addLayout(r1);
            QHBoxLayout* r2 = new QHBoxLayout;
            r2->addWidget(makePill(QString("FASTEST: %1 \u00b7 %2").arg(routeText(*fastest), qs(formatDuration(fastest->totalMinutes))), "pillBlue"));
            r2->addStretch();
            cv->addLayout(r2);
        } else {
            cv->addWidget(makeLabel("Only a nonstop flight is available on this route.", "muted"));
        }
        cv->addWidget(makeLabel("Prices are per adult.", "muted"));
        routesLayout_->addWidget(cmp);
    }

    const int n = static_cast<int>(pax_.size());
    for (std::size_t i = 0; i < options_.size(); ++i) {
        const RouteOption& o = options_[i];
        int left = system_.seatsLeft(o, travelDate_);

        TicketCard* card = new TicketCard(i == 0, 116);
        card->setObjectName("ticket");
        addShadow(card, 20, 6);
        QHBoxLayout* h = new QHBoxLayout(card);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(0);

        QWidget* leftBox = new QWidget;
        QVBoxLayout* lv = new QVBoxLayout(leftBox);
        lv->setContentsMargins(20, 16, 12, 16);
        lv->setSpacing(6);
        QHBoxLayout* tags = new QHBoxLayout;
        tags->setSpacing(6);
        if (o.topPick) tags->addWidget(makePill("TOP PICK", "pillCoral"));
        if (!o.tags.empty()) tags->addWidget(makePill(qs(o.tags[0]).toUpper(), o.topPick ? "pillGray" : "pillCoral"));
        tags->addStretch();
        lv->addLayout(tags);
        lv->addWidget(makeLabel(routeText(o), "routeBig"));
        lv->addWidget(makeLabel(QString("%1  \u00b7  %2").arg(o.stops == 0 ? QString("Nonstop") : QString("%1 stop%2").arg(o.stops).arg(o.stops == 1 ? "" : "s"),
                                                             qs(formatDuration(o.totalMinutes))), "muted"));
        if (o.stops > 0) lv->addWidget(makeLabel(QString::fromUtf8("\u23F1 ") + viaText(o) + QString::fromUtf8("  \u00b7  ") + qs(formatDuration(LAYOVER_MIN)) + " transit", "transit"));
        const bool low = (left < n) || left <= 2;
        lv->addWidget(makeLabel(left == 0 ? QString("Full - waiting list")
                                : left < n ? QString("%1 seat%2 left - waiting list").arg(left).arg(left == 1 ? "" : "s")
                                           : QString("%1 seat%2 left").arg(left).arg(left == 1 ? "" : "s"), low ? "seatsLow" : "seats"));

        QWidget* rightBox = new QWidget;
        rightBox->setFixedWidth(116);
        QVBoxLayout* rv = new QVBoxLayout(rightBox);
        rv->setContentsMargins(6, 10, 10, 10);
        rv->addStretch();
        QLabel* price = makeLabel(money(o.adultFare), "price");
        price->setAlignment(Qt::AlignCenter);
        QLabel* per = makeLabel("per person", "perPerson");
        per->setAlignment(Qt::AlignCenter);
        rv->addWidget(price);
        rv->addWidget(per);
        rv->addStretch();

        h->addWidget(leftBox, 1);
        h->addWidget(rightBox);
        passClicks(card);
        card->onClick = [this, i]() { onRouteChosen(static_cast<int>(i)); };
        routesLayout_->addWidget(card);
    }
    routesLayout_->addWidget(makeLabel("Prices are per adult. Children (2-11) pay 75%.", "muted"));
    routesLayout_->addStretch();
}

void MainWindow::onRouteChosen(int index) {
    if (index < 0 || index >= static_cast<int>(options_.size())) return;
    chosen_ = options_[index];
    legDates_ = system_.legDates(chosen_, travelDate_);
    selectedSeats_.clear();
    buildSeatPage();
    pages_->setCurrentIndex(PSeats);
}

// ===========================================================================
//  PAGE 2 - Pick your seats   (step 3 of 4)  (+ passenger details, bottom bar)
// ===========================================================================
void MainWindow::buildSeatPage() {
    if (!seatLayout_) {
        QWidget* page = new QWidget;
        QVBoxLayout* pv = new QVBoxLayout(page);
        pv->setContentsMargins(0, 0, 0, 0);
        pv->setSpacing(0);

        QWidget* content = new QWidget;
        content->setObjectName("pageCream");
        content->setAttribute(Qt::WA_StyledBackground, true);
        seatLayout_ = new QVBoxLayout(content);
        seatLayout_->setContentsMargins(22, 30, 22, 24);
        seatLayout_->setSpacing(14);
        pv->addWidget(makeScroll(content), 1);

        QFrame* bar = new QFrame;                                         // fixed bar at the bottom (not scrolling)
        bar->setObjectName("bottomBar");
        QVBoxLayout* bv = new QVBoxLayout(bar);
        bv->setContentsMargins(22, 18, 22, 16);
        bv->setSpacing(12);
        QHBoxLayout* top = new QHBoxLayout;
        QVBoxLayout* left = new QVBoxLayout;
        left->setSpacing(2);
        barSeats_ = new QLabel;
        barSeats_->setStyleSheet("color:white; font-size:19px; font-weight:800;");
        barSub_ = new QLabel;
        barSub_->setStyleSheet("color:#9AA8C1; font-size:13px;");
        barSub_->setWordWrap(true);
        left->addWidget(barSeats_);
        left->addWidget(barSub_);
        barTotal_ = new QLabel;
        barTotal_->setStyleSheet("color:white; font-size:32px; font-weight:800;");
        top->addLayout(left, 1);
        top->addWidget(barTotal_);
        bv->addLayout(top);
        barButton_ = makeButton("Confirm seats", "cta");
        connect(barButton_, &QPushButton::clicked, this, [this]() { onConfirmSeats(); });
        bv->addWidget(barButton_);
        pv->addWidget(bar);
        pages_->addWidget(page);
    }
    clearLayout(seatLayout_);
    nameEdits_.clear();
    ageBoxes_.clear();
    seatButtons_.clear();
    seatState_.assign(SEATS_PER_FLIGHT, 0);

    pageHeader(seatLayout_, 3, "Pick your seats", "Tap a free seat to select it");
    if (chosen_.flights.empty()) {
        seatLayout_->addStretch();
        barSeats_->setText("Choose a flight first");
        barSub_->setText("");
        barTotal_->setText("");
        barButton_->setEnabled(false);
        return;
    }
    barButton_->setEnabled(true);

    const int n = static_cast<int>(pax_.size());
    std::vector<int> blocked = system_.blockedLegs(chosen_, travelDate_, n);

    // --- legend ---
    QHBoxLayout* legend = new QHBoxLayout;
    legend->addStretch();
    auto key = [&](const QString& text, const QString& style) {
        QLabel* box = new QLabel;
        box->setFixedSize(20, 20);
        box->setStyleSheet(style);
        legend->addWidget(box);
        legend->addWidget(makeLabel(text, "muted"));
        legend->addSpacing(12);
    };
    key("Free", "background:white; border:2px solid #9AA8C1; border-radius:6px;");
    key("Taken", "background:#E5DCCA; border-radius:6px;");
    key("Yours", "background:#FE6949; border:2px solid #0B1C3A; border-radius:6px;");
    legend->addStretch();
    seatLayout_->addLayout(legend);

    // --- plane with the seat map ---
    QFrame* plane = new QFrame;
    plane->setObjectName("planeCard");
    QVBoxLayout* pv = new QVBoxLayout(plane);
    pv->setContentsMargins(16, 28, 16, 20);
    pv->setSpacing(10);
    QLabel* front = makeCaps("FRONT", "stepLabel");
    front->setAlignment(Qt::AlignCenter);
    pv->addWidget(front);

    QGridLayout* grid = new QGridLayout;
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(8);
    grid->setColumnMinimumWidth(0, 16);
    grid->setColumnMinimumWidth(4, 16);
    const char* letters[] = {"A", "B", "C", "", "D", "E", "F"};                // column 4 = aisle
    for (int c = 0; c < 7; ++c) {
        QLabel* h = makeLabel(letters[c], "h3");
        h->setAlignment(Qt::AlignCenter);
        grid->addWidget(h, 0, c + 1);
    }
    for (int r = 0; r < SEAT_ROWS; ++r) {
        QLabel* rowNo = makeLabel(QString::number(r + 1), "muted");
        rowNo->setAlignment(Qt::AlignCenter);
        grid->addWidget(rowNo, r + 1, 0);
        for (int c = 0; c < SEAT_COLS; ++c) {
            int seat = r * SEAT_COLS + c;
            QPushButton* b = new QPushButton(qs(seatLabel(seat)));
            b->setMinimumSize(30, 40);
            b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            bool free = system_.seatIsFree(chosen_.flights[0], legDates_[0], seat);
            seatState_[seat] = free ? 1 : 0;
            styleSeat(b, seatState_[seat]);
            connect(b, &QPushButton::clicked, this, [this, seat]() { onSeatClicked(seat); });
            seatButtons_.push_back(b);
            grid->addWidget(b, r + 1, c < 3 ? c + 1 : c + 2);                  // skip the aisle column (4)
        }
    }
    for (int c : {1, 2, 3, 5, 6, 7}) grid->setColumnStretch(c, 1);
    pv->addLayout(grid);
    seatLayout_->addWidget(plane);

    const Flight& first = network_.flight(chosen_.flights[0]);
    seatLayout_->addWidget(makeLabel(blocked.empty()
        ? QString("Seat map of flight %1 (%2 \u2192 %3). The other flights of this route get seats automatically.")
              .arg(qs(first.id), qs(network_.airport(first.from).code), qs(network_.airport(first.to).code))
        : QString("There are not enough free seats for %1 passenger%2 - you can join the waiting list.").arg(n).arg(n == 1 ? "" : "s"), "muted"));

    // --- itinerary (flights + transit) ---
    QVBoxLayout* it;
    QFrame* itin = makeCard(it);
    it->addWidget(makeLabel("Your itinerary", "h1"));
    addItinerary(it, chosen_, travelDate_);
    seatLayout_->addWidget(itin);

    // --- passengers ---
    QVBoxLayout* nm;
    QFrame* names = makeCard(nm);
    nm->addWidget(makeLabel("Passenger details", "h1"));
    int adultNo = 0, childNo = 0;
    for (const Passenger& q : pax_) {
        nm->addWidget(makeCaps(q.child ? QString("CHILD %1").arg(++childNo) : QString("ADULT %1").arg(++adultNo), "field"));
        QLineEdit* e = new QLineEdit;
        e->setPlaceholderText("Full name");
        e->setText(qs(q.name));
        nm->addWidget(e);
        nameEdits_.push_back(e);
        if (q.child) {
            nm->addWidget(makeCaps("CHILD AGE (2-11)", "field"));
            QSpinBox* age = new QSpinBox;
            age->setRange(2, 11);
            age->setValue(q.age >= 2 && q.age <= 11 ? q.age : 7);
            nm->addWidget(age);
            ageBoxes_.push_back(age);
        } else {
            ageBoxes_.push_back(nullptr);
        }
    }
    seatLayout_->addWidget(names);
    seatLayout_->addStretch();
    updateSeatBar();
}

void MainWindow::updateSeatBar() {
    if (chosen_.flights.empty()) return;
    const int n = static_cast<int>(pax_.size());
    const bool waitlist = !system_.blockedLegs(chosen_, travelDate_, n).empty();
    if (waitlist) barSeats_->setText("Waiting list");
    else if (static_cast<int>(selectedSeats_.size()) == n) barSeats_->setText("Seats " + qs(BookingSystem::seatsText(selectedSeats_)));
    else barSeats_->setText(QString("Select %1 seat%2 (%3/%1)").arg(n).arg(n == 1 ? "" : "s").arg(selectedSeats_.size()));
    barSub_->setText(QString("%1 \u00b7 %2").arg(passengersText(adults_, children_), routeText(chosen_)));
    barTotal_->setText(money(system_.fareFor(chosen_, pax_)));
    barButton_->setText(waitlist ? "Join waiting list" : "Confirm seats");
}

void MainWindow::styleSeat(QPushButton* b, int state) {
    QString base = "border-radius: 12px; font-size: 12px; font-weight: 800;";
    if (state == 0)      { b->setEnabled(false); b->setStyleSheet(base + "background:#E5DCCA; color:#E5DCCA; border:none;"); }
    else if (state == 1) { b->setEnabled(true);  b->setStyleSheet(base + "background:white; color:#FFFFFF; border:2px solid #9AA8C1;"); }
    else                 { b->setEnabled(true);  b->setStyleSheet(base + "background:#FE6949; color:#0B1C3A; border:2px solid #0B1C3A;"); }
}

void MainWindow::onSeatClicked(int seat) {
    const int n = static_cast<int>(pax_.size());
    if (seatState_[seat] == 2) {                                              // un-select
        for (std::size_t i = 0; i < selectedSeats_.size(); ++i)
            if (selectedSeats_[i] == seat) { selectedSeats_.erase(selectedSeats_.begin() + i); break; }
        seatState_[seat] = 1;
    } else if (seatState_[seat] == 1) {
        if (static_cast<int>(selectedSeats_.size()) >= n) { info(QString("You already selected %1 seat(s).").arg(n)); return; }
        selectedSeats_.push_back(seat);
        seatState_[seat] = 2;
    }
    styleSeat(seatButtons_[seat], seatState_[seat]);
    updateSeatBar();
}

void MainWindow::onConfirmSeats() {
    // 1) validate names and children ages
    static const QRegularExpression nameRx(QStringLiteral("^[\\p{L}][\\p{L} .'\\-]{1,48}$"));
    for (std::size_t i = 0; i < pax_.size(); ++i) {
        QString name = nameEdits_[i]->text().trimmed();
        if (!nameRx.match(name).hasMatch()) {
            warn(QString("Please enter a valid full name for passenger %1 (letters only, at least 2 characters).").arg(i + 1));
            return;
        }
        pax_[i].name = name.toStdString();
        if (pax_[i].child && ageBoxes_[i]) pax_[i].age = static_cast<QSpinBox*>(ageBoxes_[i])->value();
    }

    // 2) seats or waiting list
    const int n = static_cast<int>(pax_.size());
    std::vector<int> blocked = system_.blockedLegs(chosen_, travelDate_, n);
    bool join = false;
    if (!blocked.empty()) {
        const Flight& f = network_.flight(chosen_.flights[blocked[0]]);
        auto answer = QMessageBox::question(this, "Aerio",
            QString("Flight %1 does not have enough free seats.\n\nJoin the waiting list? You will be confirmed automatically "
                    "(first come, first served) when a seat becomes free.").arg(qs(f.id)));
        if (answer != QMessageBox::Yes) return;
        join = true;
    } else if (static_cast<int>(selectedSeats_.size()) != n) {
        warn(QString("Please select exactly %1 seat(s).").arg(n));
        return;
    }

    // 3) create the booking
    std::string err;
    Booking* b = system_.book(chosen_, travelDate_, pax_, selectedSeats_, join, err);
    if (!b) {
        warn(qs(err));
        selectedSeats_.clear();
        buildSeatPage();                                                       // seats may have changed
        return;
    }
    lastBooking_ = b;
    buildBookedPage();
    pages_->setCurrentIndex(PBooked);
}

// ===========================================================================
//  PAGE 3 - You're booked!   (step 4 of 4)  - boarding pass
// ===========================================================================
void MainWindow::buildBookedPage() {
    if (!bookedLayout_) bookedLayout_ = createPage();
    clearLayout(bookedLayout_);

    bookedLayout_->addWidget(makeCaps("STEP 4 OF 4", "stepLabel"));
    bookedLayout_->addWidget(new StepBar(4, 4, NAVY, DIM_CREAM));
    bookedLayout_->addSpacing(6);
    const bool waiting = lastBooking_ && lastBooking_->status == BookingStatus::Waitlisted;
    QHBoxLayout* title = new QHBoxLayout;
    title->setSpacing(14);
    QLabel* check = new QLabel;
    check->setObjectName("checkCircle");
    check->setFixedSize(56, 56);
    check->setAlignment(Qt::AlignCenter);
    check->setPixmap(checkPixmap(30, NAVY));
    title->addWidget(check);
    title->addWidget(makeLabel(waiting ? "You're on the waiting list" : "You\u2019re booked!", "title"), 1);
    bookedLayout_->addLayout(title);
    if (!lastBooking_) { bookedLayout_->addStretch(); return; }
    const Booking& b = *lastBooking_;
    const Flight& f0 = network_.flight(b.route.flights[0]);
    const Flight& fl = network_.flight(b.route.flights.back());

    // --- boarding pass ---
    PassCard* pass = new PassCard;
    addShadow(pass, 26, 8);
    QVBoxLayout* pv = new QVBoxLayout(pass);
    pv->setContentsMargins(0, 0, 0, 0);
    pv->setSpacing(0);

    QWidget* top = new QWidget;
    QVBoxLayout* tv = new QVBoxLayout(top);
    tv->setContentsMargins(24, 22, 24, 18);
    tv->setSpacing(10);
    QHBoxLayout* rt = new QHBoxLayout;
    auto side = [&](const QString& code, const QString& city, bool right) {
        QVBoxLayout* v = new QVBoxLayout;
        v->setSpacing(0);
        QLabel* c = makeLabel(code, "codeBig");
        QLabel* t = makeLabel(city, "cityMuted");
        if (right) { c->setAlignment(Qt::AlignRight); t->setAlignment(Qt::AlignRight); }
        v->addWidget(c);
        v->addWidget(t);
        return v;
    };
    rt->addLayout(side(qs(network_.airport(f0.from).code), qs(network_.airport(f0.from).city), false), 1);
    QLabel* planeIcon = new QLabel;
    planeIcon->setPixmap(planePixmap(34, CORAL));
    rt->addWidget(planeIcon);
    rt->addLayout(side(qs(network_.airport(fl.to).code), qs(network_.airport(fl.to).city), true), 1);
    tv->addLayout(rt);
    tv->addWidget(makeLabel(viaText(b.route) + QString::fromUtf8("  \u00b7  ") + fmtDate(b.travelDate), "muted"));
    pv->addWidget(top);
    pass->setTop(top);

    QWidget* bottom = new QWidget;
    QVBoxLayout* bv = new QVBoxLayout(bottom);
    bv->setContentsMargins(24, 20, 24, 22);
    bv->setSpacing(10);
    for (std::size_t i = 0; i < b.passengers.size(); ++i) {
        const Passenger& q = b.passengers[i];
        QHBoxLayout* r = new QHBoxLayout;
        QVBoxLayout* l = new QVBoxLayout;
        l->setSpacing(0);
        l->addWidget(makeCaps(q.child ? "CHILD" : "PASSENGER", "field"));
        l->addWidget(makeLabel(qs(q.name) + (q.child ? QString("  (age %1)").arg(q.age) : QString()), "h2"));
        QVBoxLayout* s = new QVBoxLayout;
        s->setSpacing(0);
        QLabel* sc = makeCaps("SEAT", "field");
        sc->setAlignment(Qt::AlignRight);
        QLabel* sv = makeLabel(waiting || b.legSeats.empty() || i >= b.legSeats[0].size() ? QString::fromUtf8("\u2014") : qs(seatLabel(b.legSeats[0][i])), "h2");
        sv->setAlignment(Qt::AlignRight);
        s->addWidget(sc);
        s->addWidget(sv);
        r->addLayout(l, 1);
        r->addLayout(s);
        bv->addLayout(r);
    }
    if (waiting) bv->addWidget(makePill(QString("Waiting list position #%1").arg(system_.waitPosition(b)), "pillAmber"));
    if (b.route.stops > 0) bv->addWidget(makePill(QString::fromUtf8("\u23F1 Transit: ") + transitText(b.route), "pillAmber"));
    QHBoxLayout* idRow = new QHBoxLayout;
    QVBoxLayout* idv = new QVBoxLayout;
    idv->setSpacing(0);
    idv->addWidget(makeCaps("BOOKING ID", "field"));
    idv->addWidget(makeLabel(qs(b.pnr), "pnrBig"));
    idRow->addLayout(idv);
    idRow->addSpacing(18);
    idRow->addWidget(new Barcode(qs(b.pnr)), 1);
    bv->addSpacing(4);
    bv->addLayout(idRow);
    bv->addWidget(makeLabel("Total paid: " + money(b.totalPrice), "muted"));
    pv->addWidget(bottom);
    bookedLayout_->addWidget(pass);
    bookedLayout_->addStretch();

    // --- actions ---
    QPushButton* mine = makeButton("View my bookings", "cta");
    connect(mine, &QPushButton::clicked, this, [this]() { buildBookingsPage(); pages_->setCurrentIndex(PBookings); });
    bookedLayout_->addWidget(mine);
    QPushButton* hotel = makeButton(QString("Book a hotel in %1").arg(qs(network_.airport(fl.to).city)), "outline");
    connect(hotel, &QPushButton::clicked, this, [this]() { if (lastBooking_) openHotelsForBooking(*lastBooking_); });
    bookedLayout_->addWidget(hotel);
    QPushButton* again = makeButton("Book another flight", "outline");
    connect(again, &QPushButton::clicked, this, [this]() { pages_->setCurrentIndex(PSearch); });
    bookedLayout_->addWidget(again);
}

// ===========================================================================
//  PAGE 4 - My bookings   (flights + hotel stays; search uses the hash tables)
// ===========================================================================
void MainWindow::buildBookingsPage() {
    if (!bookingsLayout_) bookingsLayout_ = createPage();
    QString keep = pnrSearch_ ? pnrSearch_->text() : QString();
    clearLayout(bookingsLayout_);

    pageHeader(bookingsLayout_, 0, "My bookings", "Manage your trips");
    pnrSearch_ = new QLineEdit;
    pnrSearch_->setPlaceholderText("Search by booking code (ABC-123 or HTL-12345)");
    pnrSearch_->setText(keep);
    pnrSearch_->setClearButtonEnabled(true);
    connect(pnrSearch_, &QLineEdit::returnPressed, this, [this]() { buildBookingsPage(); });
    connect(pnrSearch_, &QLineEdit::textChanged, this, [this](const QString& t) { if (t.isEmpty()) buildBookingsPage(); });
    bookingsLayout_->addWidget(pnrSearch_);

    // collect the bookings (newest first)
    std::vector<Booking*> flights;
    std::vector<HotelBooking*> stays;
    QString query = pnrSearch_->text().trimmed();
    if (!query.isEmpty()) {
        if (Booking* f = system_.findByPnr(query.toStdString())) flights.push_back(f);                // hash table lookup
        if (HotelBooking* h = hotels_.findByCode(query.toStdString())) stays.push_back(h);           // hash table lookup
    } else {
        for (auto* node = system_.bookings().head(); node; node = node->next) flights.insert(flights.begin(), &node->data);
        for (auto* node = hotels_.bookings().head(); node; node = node->next) stays.insert(stays.begin(), &node->data);
    }
    if (flights.empty() && stays.empty())
        bookingsLayout_->addWidget(makeLabel(query.isEmpty() ? "No bookings yet. Search for a flight to book your first trip."
                                                             : "No booking found with this code.", "muted"));

    // ---- flights ----
    for (Booking* b : flights) {
        QVBoxLayout* in;
        QFrame* card = makeCard(in);
        in->setSpacing(10);
        QHBoxLayout* pillRow = new QHBoxLayout;
        if (b->status == BookingStatus::Confirmed)       pillRow->addWidget(makePill("Confirmed", "pillGreen"));
        else if (b->status == BookingStatus::Waitlisted) pillRow->addWidget(makePill("Waitlisted", "pillAmber"));
        else                                             pillRow->addWidget(makePill("Cancelled", "pillRed"));
        pillRow->addStretch();
        in->addLayout(pillRow);
        in->addWidget(makeLabel(routeText(b->route), "routeBig"));

        QString line = qs(b->pnr);
        if (b->status == BookingStatus::Confirmed && !b->legSeats.empty() && !b->legSeats[0].empty())
            line += QString("  \u00b7  Seats ") + qs(BookingSystem::seatsText(b->legSeats[0]));
        if (b->status == BookingStatus::Waitlisted) line += QString("  \u00b7  waiting list #%1").arg(system_.waitPosition(*b));
        line += QString("  \u00b7  ") + fmtDate(b->travelDate);
        in->addWidget(makeLabel(line, "muted"));
        if (b->route.stops > 0) in->addWidget(makeLabel(QString::fromUtf8("\u23F1 ") + viaText(b->route) + QString::fromUtf8("  \u00b7  ") + timeText(b->route), "transit"));
        QStringList names;
        for (const Passenger& q : b->passengers) names << qs(q.name);
        in->addWidget(makeLabel(names.join(", "), "muted"));
        in->addWidget(makeDash());

        QString pnr = qs(b->pnr);
        if (b->status == BookingStatus::Cancelled) {
            QPushButton* undo = makeButton("Undo cancellation", "outline");
            connect(undo, &QPushButton::clicked, this, [this, pnr]() { onUndoCancel(pnr); });
            in->addWidget(undo);
        } else {
            QPushButton* cancel = makeButton("Cancel booking", "outlineDanger");
            connect(cancel, &QPushButton::clicked, this, [this, pnr]() { onCancelBooking(pnr); });
            in->addWidget(cancel);
        }
        bookingsLayout_->addWidget(card);
    }

    // ---- hotel stays ----
    if (!stays.empty()) bookingsLayout_->addWidget(makeLabel("Hotel stays", "h1"));
    for (HotelBooking* h : stays) {
        const Hotel& hotel = hotels_.hotel(h->hotel);
        QVBoxLayout* in;
        QFrame* card = makeCard(in);
        in->setSpacing(10);
        QHBoxLayout* pillRow = new QHBoxLayout;
        pillRow->addWidget(h->cancelled ? makePill("Cancelled", "pillRed") : makePill("Confirmed", "pillGreen"));
        pillRow->addStretch();
        in->addLayout(pillRow);
        in->addWidget(makeLabel(qs(hotel.name), "routeBig"));
        in->addWidget(makeLabel(QString("%1  \u00b7  %2 \u2192 %3  \u00b7  %4 night%5").arg(qs(h->code), fmtDate(h->checkIn), fmtDate(h->checkOut))
                                    .arg(h->nights).arg(h->nights == 1 ? "" : "s"), "muted"));
        in->addWidget(makeLabel(QString("%1 x %2  \u00b7  %3  \u00b7  %4").arg(h->rooms).arg(qs(hotel.rooms[h->roomType].name), qs(h->guestName), money(h->total)), "muted"));
        if (!h->cancelled) {
            in->addWidget(makeDash());
            QString code = qs(h->code);
            QPushButton* cancel = makeButton("Cancel hotel booking", "outlineDanger");
            connect(cancel, &QPushButton::clicked, this, [this, code]() { onCancelHotel(code); });
            in->addWidget(cancel);
        }
        bookingsLayout_->addWidget(card);
    }
    bookingsLayout_->addStretch();
}

void MainWindow::onCancelBooking(const QString& pnr) {
    if (QMessageBox::question(this, "Aerio", QString("Cancel booking %1?").arg(pnr)) != QMessageBox::Yes) return;
    std::string err;
    if (!system_.cancel(pnr.toStdString(), err)) warn(qs(err));
    buildBookingsPage();
}

void MainWindow::onUndoCancel(const QString& pnr) {
    std::string err;
    if (!system_.undoCancel(pnr.toStdString(), err)) warn(qs(err));
    buildBookingsPage();
}

void MainWindow::onCancelHotel(const QString& code) {
    if (QMessageBox::question(this, "Aerio", QString("Cancel hotel booking %1?").arg(code)) != QMessageBox::Yes) return;
    std::string err;
    if (hotels_.cancel(code.toStdString(), err)) system_.logActivity("Cancelled", code.toStdString() + " - hotel");
    else warn(qs(err));
    buildBookingsPage();
}

// ===========================================================================
//  PAGE 5 - Admin dashboard (dark)
// ===========================================================================
void MainWindow::buildAdminPage() {
    if (!adminLayout_) adminLayout_ = createPage(true);
    clearLayout(adminLayout_);

    adminLayout_->addWidget(makeCaps("AERIO ADMIN", "adminKicker"));
    adminLayout_->addWidget(makeLabel("Dashboard", "adminTitle"));

    const int filled = system_.seatsFilledPercent();
    QHBoxLayout* stats = new QHBoxLayout;
    stats->setSpacing(10);
    auto stat = [&](const QString& label, const QString& value, const char* valueStyle) {
        QVBoxLayout* in;
        QFrame* c = makeCard(in, "cardDark");
        in->setContentsMargins(16, 14, 16, 14);
        in->setSpacing(2);
        in->addWidget(makeLabel(label, "adminLabel"));
        in->addWidget(makeLabel(value, valueStyle));
        stats->addWidget(c, 1);
    };
    stat("Bookings", QString::number(system_.confirmedCount()), "adminValue");
    stat("Cancelled", QString::number(system_.cancelledCount()), "adminCoral");
    stat("Seats filled", QString("%1%").arg(filled), "adminValue");
    adminLayout_->addLayout(stats);

    QVBoxLayout* occ;
    QFrame* occCard = makeCard(occ, "cardDark");
    QHBoxLayout* occTop = new QHBoxLayout;
    occTop->addWidget(makeLabel("Seat occupancy", "adminRow"), 1);
    occTop->addWidget(makeLabel(QString("%1%").arg(filled), "adminRow"));
    occ->addLayout(occTop);
    QFrame* track = new QFrame;
    track->setObjectName("barTrack");
    track->setFixedHeight(12);
    QHBoxLayout* th = new QHBoxLayout(track);
    th->setContentsMargins(0, 0, 0, 0);
    th->setSpacing(0);
    QFrame* fill = new QFrame;
    fill->setObjectName("barFill");
    th->addWidget(fill, qMax(filled, 1));
    th->addStretch(qMax(100 - filled, 1));
    occ->addWidget(track);
    occ->addWidget(makeLabel(QString("%1 active hotel stay%2").arg(hotels_.activeCount()).arg(hotels_.activeCount() == 1 ? "" : "s"), "adminLabel"));
    adminLayout_->addWidget(occCard);

    QVBoxLayout* act;
    QFrame* actCard = makeCard(act, "cardDark");
    act->setSpacing(10);
    act->addWidget(makeLabel("Recent activity", "adminH"));
    int shown = 0;
    for (auto* node = system_.activity().head(); node && shown < 4; node = node->next, ++shown) {
        const std::string& kind = node->data.kind;
        QString pillText = qs(kind), sub, pill = "pillBlue";
        if (kind == "Cancelled")     { pill = "pillRed";   sub = "Booking cancelled"; }
        else if (kind == "Promoted") { pill = "pillBlue";  sub = "Moved up from the waiting list"; pillText = "Upgraded"; }
        else if (kind == "Added")    { pill = "pillNew";   sub = "New booking"; pillText = "New"; }
        else if (kind == "Restored") { pill = "pillNew";   sub = "Booking restored"; }
        else if (kind == "Hotel")    { pill = "pillAmber"; sub = "Hotel booked"; }
        act->addWidget(makeDash(true));
        QHBoxLayout* row = new QHBoxLayout;
        QVBoxLayout* l = new QVBoxLayout;
        l->setSpacing(0);
        l->addWidget(makeLabel(qs(node->data.text), "adminRow"));
        l->addWidget(makeLabel(sub, "adminLabel"));
        row->addLayout(l, 1);
        row->addWidget(makePill(pillText, pill.toUtf8().constData()));
        act->addLayout(row);
    }
    if (shown == 0) act->addWidget(makeLabel("No activity yet.", "adminLabel"));
    adminLayout_->addWidget(actCard);
    adminLayout_->addStretch();

    QPushButton* add = makeButton("Add flight", "cta");
    connect(add, &QPushButton::clicked, this, [this]() { onAddFlight(); });
    adminLayout_->addWidget(add);
}

void MainWindow::onAddFlight() {
    int from = -1, to = -1;
    QDialog dlg(this);
    dlg.setObjectName("dlg");
    dlg.setWindowTitle("Add flight");
    QVBoxLayout* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(22, 22, 22, 22);
    v->setSpacing(12);
    v->addWidget(makeLabel("Add flight", "h1"));

    QLabel* fromValue = nullptr;
    QLabel* toValue = nullptr;
    QFrame* fromBtn = makeFieldButton("FROM", fromValue, "Choose airport");
    QFrame* toBtn = makeFieldButton("TO", toValue, "Choose airport");
    v->addWidget(fromBtn);
    v->addWidget(toBtn);
    setClick(fromBtn, [&]() {
        int i = pickAirport("Flying from", from);
        if (i >= 0) { from = i; fromValue->setText(qs(network_.airport(i).code) + " \u00b7 " + qs(network_.airport(i).city)); }
    });
    setClick(toBtn, [&]() {
        int i = pickAirport("Flying to", to);
        if (i >= 0) { to = i; toValue->setText(qs(network_.airport(i).code) + " \u00b7 " + qs(network_.airport(i).city)); }
    });

    QDoubleSpinBox* fare = new QDoubleSpinBox;
    fare->setRange(1, 20000);
    fare->setDecimals(0);
    fare->setValue(500);
    fare->setPrefix("$ ");
    QSpinBox* hours = new QSpinBox;
    hours->setRange(0, 25);
    hours->setValue(5);
    hours->setSuffix(" h");
    QSpinBox* mins = new QSpinBox;
    mins->setRange(0, 59);
    mins->setSuffix(" min");
    QTimeEdit* dep = new QTimeEdit(QTime(10, 0));
    v->addWidget(makeCaps("ADULT FARE", "field"));
    v->addWidget(fare);
    v->addWidget(makeCaps("DURATION", "field"));
    QHBoxLayout* dur = new QHBoxLayout;
    dur->addWidget(hours);
    dur->addWidget(mins);
    v->addLayout(dur);
    v->addWidget(makeCaps("DEPARTURE TIME", "field"));
    v->addWidget(dep);
    QPushButton* ok = makeButton("Add flight", "cta");
    QPushButton* cancel = makeButton("Cancel", "outline");
    v->addWidget(ok);
    v->addWidget(cancel);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.setMinimumWidth(qMin(width(), 420));

    while (dlg.exec() == QDialog::Accepted) {
        std::string err;
        int idx = network_.addFlight(from, to, fare->value(), hours->value() * 60 + mins->value(),
                                     dep->time().hour() * 60 + dep->time().minute(), err);
        if (idx < 0) { warn(qs(err)); continue; }                              // show the problem, let the admin fix it
        const Flight& f = network_.flight(idx);
        system_.logActivity("Added", f.id + " " + network_.airport(f.from).code + " > " + network_.airport(f.to).code);
        break;
    }
    buildAdminPage();
}

// ===========================================================================
//  PAGE 6 - Find a stay   (hotels near the airport)
// ===========================================================================
void MainWindow::buildHotelsPage() {
    hotelsLayout_ = createPage();
    pageHeader(hotelsLayout_, 0, "Find a stay", "Hotels close to the airport");

    QFrame* destBtn = makeFieldButton("DESTINATION", hotelDestValue_, "");
    QFrame* dateBtn = makeFieldButton("CHECK-IN", hotelDateValue_, "");
    QFrame* stayBtn = makeFieldButton("STAY", hotelStayValue_, "");
    hotelsLayout_->addWidget(destBtn);
    hotelsLayout_->addWidget(dateBtn);
    hotelsLayout_->addWidget(stayBtn);

    hotelsLayout_->addWidget(makeLabel("Sort by", "h3"));
    QHBoxLayout* chips = new QHBoxLayout;
    chips->setSpacing(10);
    hotelSortGroup_ = new QButtonGroup(this);
    hotelSortGroup_->setExclusive(true);
    const char* names[] = {"Nearest", "Cheapest", "Top rated"};
    for (int i = 0; i < 3; ++i) {
        QPushButton* chip = makeButton(names[i], "chip");
        chip->setCheckable(true);
        hotelSortGroup_->addButton(chip, i);
        chips->addWidget(chip, 1);
        if (i == 0) chip->setChecked(true);
    }
    hotelsLayout_->addLayout(chips);
    QPushButton* show = makeButton("Show hotels", "cta");
    hotelsLayout_->addWidget(show);

    hotelResults_ = new QVBoxLayout;
    hotelResults_->setSpacing(14);
    hotelsLayout_->addLayout(hotelResults_);
    hotelsLayout_->addStretch();

    setClick(destBtn, [this]() {
        int i = pickAirport("Where do you want to stay?", hotelAirport_);
        if (i >= 0) { hotelAirport_ = i; refreshHotelForm(); }
    });
    setClick(dateBtn, [this]() {
        if (pickDate("Check-in date", hotels_.earliestDate(), hotels_.latestDate(), hotelDate_)) refreshHotelForm();
    });
    setClick(stayBtn, [this]() {
        std::vector<StepRow> rows = {{"Nights", "", hotelNights_, 1, MAX_NIGHTS},
                                     {"Adults", "12 years and older", hotelAdults_, 1, 9},
                                     {"Children", "2 to 11 years", hotelChildren_, 0, 8},
                                     {"Rooms", "", hotelRooms_, 1, MAX_ROOMS}};
        bool ok = stepperDialog(this, "Your stay", rows, [&rows]() {
            return rows[3].value > rows[1].value ? QString("Each room needs at least one adult. Please reduce the number of rooms.") : QString();
        });
        if (ok) { hotelNights_ = rows[0].value; hotelAdults_ = rows[1].value; hotelChildren_ = rows[2].value; hotelRooms_ = rows[3].value; refreshHotelForm(); }
    });
    connect(show, &QPushButton::clicked, this, [this]() { onSearchHotels(); });
    refreshHotelForm();
}

void MainWindow::refreshHotelForm() {
    if (hotelAirport_ >= 0) {
        const Airport& a = network_.airport(hotelAirport_);
        hotelDestValue_->setText(QString("%1 \u00b7 %2 (%3)").arg(qs(a.city), qs(a.name), qs(a.code)));
    } else {
        hotelDestValue_->setText("Choose city or airport");
    }
    hotelDateValue_->setText(fmtDate(hotelDate_));
    hotelStayValue_->setText(QString("%1 night%2  \u00b7  %3  \u00b7  %4 room%5")
                                 .arg(hotelNights_).arg(hotelNights_ == 1 ? "" : "s").arg(passengersText(hotelAdults_, hotelChildren_))
                                 .arg(hotelRooms_).arg(hotelRooms_ == 1 ? "" : "s"));
}

// Opens the hotel page for the destination of a flight booking.
void MainWindow::openHotelsForBooking(const Booking& b) {
    const Flight& last = network_.flight(b.route.flights.back());
    hotelAirport_ = last.to;
    Date arrive = arrivalDate(network_, b.route, b.travelDate);
    if (arrive < hotels_.earliestDate()) arrive = hotels_.earliestDate();
    hotelDate_ = arrive;
    int adults = 0, children = 0;
    for (const Passenger& q : b.passengers) (q.child ? children : adults)++;
    hotelAdults_ = qMax(1, adults);
    hotelChildren_ = children;
    hotelRooms_ = 1;
    refreshHotelForm();
    clearLayout(hotelResults_);
    pages_->setCurrentIndex(PHotels);
    onSearchHotels();
}

void MainWindow::onSearchHotels() {
    if (hotelAirport_ < 0) { warn("Please choose the city / airport where you want to stay."); return; }
    if (!hotels_.isDateAllowed(hotelDate_)) {
        warn(QString("Please choose a check-in date between %1 and %2.").arg(fmtDate(hotels_.earliestDate()), fmtDate(hotels_.latestDate())));
        return;
    }
    if (hotelRooms_ > hotelAdults_) { warn("Each room needs at least one adult. Please reduce the number of rooms."); return; }

    HotelSort sort = HotelSort::Nearest;
    if (hotelSortGroup_->checkedId() == 1) sort = HotelSort::Cheapest;
    else if (hotelSortGroup_->checkedId() == 2) sort = HotelSort::TopRated;
    hotelList_ = hotels_.hotelsNear(hotelAirport_, sort);

    const Airport& a = network_.airport(hotelAirport_);
    clearLayout(hotelResults_);
    hotelResults_->addWidget(makeLabel(QString("%1 hotels near %2 airport (%3)").arg(hotelList_.size()).arg(qs(a.city), qs(a.code)), "h1"));

    for (int idx : hotelList_) {
        const Hotel& h = hotels_.hotel(idx);
        ClickFrame* card = new ClickFrame;
        card->setObjectName("hotelCard");
        addShadow(card, 20, 6);
        QVBoxLayout* v = new QVBoxLayout(card);
        v->setContentsMargins(20, 16, 20, 16);
        v->setSpacing(6);

        QHBoxLayout* top = new QHBoxLayout;
        top->addWidget(makeLabel(qs(h.name), "routeBig"), 1);
        top->addWidget(makePill(QString::fromUtf8("\u2605 %1").arg(h.rating, 0, 'f', 1), "pillGreen"));
        v->addLayout(top);
        v->addWidget(makeLabel(starsText(h.stars), "stars"));
        v->addWidget(makeLabel(QString("%1 km from %2").arg(h.distanceKm, 0, 'f', 1).arg(qs(a.name)), "muted"));
        QHBoxLayout* tags = new QHBoxLayout;
        tags->setSpacing(6);
        for (std::size_t k = 0; k < h.amenities.size() && k < 2; ++k) tags->addWidget(makePill(qs(h.amenities[k]), "pillGray"));
        tags->addStretch();
        v->addLayout(tags);
        QHBoxLayout* bottom = new QHBoxLayout;
        bottom->addWidget(makeLabel("from", "muted"));
        bottom->addWidget(makeLabel(money(h.rooms[0].price), "priceCoral"));
        bottom->addWidget(makeLabel("/ night", "muted"));
        bottom->addStretch();
        v->addLayout(bottom);

        passClicks(card);
        card->onClick = [this, idx]() { onHotelChosen(idx); };
        hotelResults_->addWidget(card);
    }
}

void MainWindow::onHotelChosen(int hotelIdx) {
    hotelSelected_ = hotelIdx;
    roomSelected_ = -1;
    for (int t = 0; t < ROOM_TYPES; ++t) {                         // first room type that fits the party and is available
        const RoomType& rt = hotels_.hotel(hotelIdx).rooms[t];
        if (hotels_.roomsLeft(hotelIdx, t, hotelDate_, hotelNights_) >= hotelRooms_ &&
            rt.capacity * hotelRooms_ >= hotelAdults_ + hotelChildren_) { roomSelected_ = t; break; }
    }
    buildHotelDetailPage();
    pages_->setCurrentIndex(PHotelDetail);
}

// ===========================================================================
//  PAGE 7 - Hotel details + choose a room
// ===========================================================================
void MainWindow::buildHotelDetailPage() {
    if (!hotelDetailLayout_) hotelDetailLayout_ = createPage();
    clearLayout(hotelDetailLayout_);
    hotelGuestEdit_ = nullptr;
    hotelTotalLabel_ = nullptr;
    hotelConfirmBtn_ = nullptr;

    if (hotelSelected_ < 0) {
        pageHeader(hotelDetailLayout_, 0, "Hotel", "Choose a hotel first");
        hotelDetailLayout_->addStretch();
        return;
    }
    const Hotel& h = hotels_.hotel(hotelSelected_);
    const Airport& a = network_.airport(h.airport);
    pageHeader(hotelDetailLayout_, 0, qs(h.name),
               QString("%1  \u00b7  %2 km from %3 airport").arg(starsText(h.stars)).arg(h.distanceKm, 0, 'f', 1).arg(qs(a.code)));

    QVBoxLayout* s;
    QFrame* sum = makeCard(s);
    s->addWidget(makeLabel("Your stay", "h1"));
    s->addWidget(makeLabel(QString("%1 \u2192 %2").arg(fmtDate(hotelDate_), fmtDate(hotelDate_.addDays(hotelNights_))), "h2"));
    s->addWidget(makeLabel(QString("%1 night%2  \u00b7  %3 room%4  \u00b7  %5").arg(hotelNights_).arg(hotelNights_ == 1 ? "" : "s")
                               .arg(hotelRooms_).arg(hotelRooms_ == 1 ? "" : "s").arg(passengersText(hotelAdults_, hotelChildren_)), "muted"));
    QHBoxLayout* row = nullptr;
    for (std::size_t k = 0; k < h.amenities.size(); ++k) {
        if (k % 2 == 0) { if (row) { row->addStretch(); s->addLayout(row); } row = new QHBoxLayout; row->setSpacing(6); }
        row->addWidget(makePill(qs(h.amenities[k]), "pillGray"));
    }
    if (row) { row->addStretch(); s->addLayout(row); }
    hotelDetailLayout_->addWidget(sum);

    hotelDetailLayout_->addWidget(makeLabel("Choose a room", "h1"));
    auto roomCards = std::make_shared<std::vector<QFrame*>>();
    for (int t = 0; t < ROOM_TYPES; ++t) {
        const RoomType& rt = h.rooms[t];
        int left = hotels_.roomsLeft(hotelSelected_, t, hotelDate_, hotelNights_);
        bool fits = rt.capacity * hotelRooms_ >= hotelAdults_ + hotelChildren_;
        bool available = left >= hotelRooms_ && fits;

        ClickFrame* card = new ClickFrame;
        card->setObjectName("roomCard");
        card->setEnabled(available);
        card->setProperty("selected", t == roomSelected_);
        QVBoxLayout* v = new QVBoxLayout(card);
        v->setContentsMargins(18, 14, 18, 14);
        v->setSpacing(4);
        QHBoxLayout* top = new QHBoxLayout;
        top->addWidget(makeLabel(qs(rt.name), "h2"), 1);
        top->addWidget(makeLabel(money(rt.price) + " / night", "priceCoral"));
        v->addLayout(top);
        v->addWidget(makeLabel(!fits ? QString("Up to %1 guests per room - too small for your group").arg(rt.capacity)
                               : left < hotelRooms_ ? QString("Sold out for these dates")
                               : QString("Up to %1 guests  \u00b7  %2 room%3 left").arg(rt.capacity).arg(left).arg(left == 1 ? "" : "s"),
                               left < hotelRooms_ || !fits ? "seatsLow" : "muted"));
        passClicks(card);
        roomCards->push_back(card);
        card->onClick = [this, t, roomCards]() {
            roomSelected_ = t;
            for (std::size_t k = 0; k < roomCards->size(); ++k) {
                QFrame* c = (*roomCards)[k];
                c->setProperty("selected", static_cast<int>(k) == t);
                c->style()->unpolish(c);
                c->style()->polish(c);
            }
            updateHotelTotal();
        };
        hotelDetailLayout_->addWidget(card);
    }

    QVBoxLayout* gv;
    QFrame* guest = makeCard(gv);
    gv->addWidget(makeCaps("LEAD GUEST NAME", "field"));
    hotelGuestEdit_ = new QLineEdit;
    hotelGuestEdit_->setPlaceholderText("Full name");
    gv->addWidget(hotelGuestEdit_);
    QHBoxLayout* tot = new QHBoxLayout;
    tot->addWidget(makeLabel("Total", "h1"), 1);
    hotelTotalLabel_ = makeLabel("", "price");
    tot->addWidget(hotelTotalLabel_);
    gv->addLayout(tot);
    hotelDetailLayout_->addWidget(guest);

    hotelDetailLayout_->addStretch();
    hotelConfirmBtn_ = makeButton("Confirm booking", "cta");
    connect(hotelConfirmBtn_, &QPushButton::clicked, this, [this]() { onConfirmHotel(); });
    hotelDetailLayout_->addWidget(hotelConfirmBtn_);
    updateHotelTotal();
}

void MainWindow::updateHotelTotal() {
    if (!hotelTotalLabel_) return;
    if (roomSelected_ < 0) {
        hotelTotalLabel_->setText("-");
        if (hotelConfirmBtn_) hotelConfirmBtn_->setEnabled(false);
        return;
    }
    hotelTotalLabel_->setText(money(hotels_.totalPrice(hotelSelected_, roomSelected_, hotelRooms_, hotelNights_)));
    if (hotelConfirmBtn_) hotelConfirmBtn_->setEnabled(true);
}

void MainWindow::onConfirmHotel() {
    static const QRegularExpression nameRx(QStringLiteral("^[\\p{L}][\\p{L} .'\\-]{1,48}$"));
    QString name = hotelGuestEdit_ ? hotelGuestEdit_->text().trimmed() : QString();
    if (!nameRx.match(name).hasMatch()) { warn("Please enter a valid guest name (letters only, at least 2 characters)."); return; }
    if (roomSelected_ < 0) { warn("No room is available for these dates and guests. Try other dates."); return; }

    std::string err;
    HotelBooking* b = hotels_.book(hotelSelected_, roomSelected_, hotelRooms_, name.toStdString(),
                                   hotelAdults_, hotelChildren_, hotelDate_, hotelNights_, err);
    if (!b) { warn(qs(err)); buildHotelDetailPage(); return; }
    system_.logActivity("Hotel", b->code + " " + hotels_.hotel(b->hotel).name);
    lastHotelBooking_ = b;
    buildHotelDonePage();
    pages_->setCurrentIndex(PHotelDone);
}

// ===========================================================================
//  PAGE 8 - Stay confirmed
// ===========================================================================
void MainWindow::buildHotelDonePage() {
    if (!hotelDoneLayout_) hotelDoneLayout_ = createPage();
    clearLayout(hotelDoneLayout_);

    QHBoxLayout* title = new QHBoxLayout;
    title->setSpacing(14);
    QLabel* check = new QLabel;
    check->setObjectName("checkCircle");
    check->setFixedSize(56, 56);
    check->setAlignment(Qt::AlignCenter);
    check->setPixmap(checkPixmap(30, NAVY));
    title->addWidget(check);
    title->addWidget(makeLabel("Stay confirmed!", "title"), 1);
    hotelDoneLayout_->addLayout(title);
    if (!lastHotelBooking_) { hotelDoneLayout_->addStretch(); return; }
    const HotelBooking& b = *lastHotelBooking_;
    const Hotel& h = hotels_.hotel(b.hotel);

    QVBoxLayout* in;
    QFrame* card = makeCard(in);
    in->setSpacing(6);
    in->addWidget(makeLabel(qs(h.name), "routeBig"));
    in->addWidget(makeLabel(starsText(h.stars), "stars"));
    in->addWidget(makeLabel(QString("%1 km from %2").arg(h.distanceKm, 0, 'f', 1).arg(qs(network_.airport(h.airport).name)), "muted"));
    in->addWidget(makeDash());
    in->addWidget(makeCaps("CHECK-IN  \u2192  CHECK-OUT", "field"));
    in->addWidget(makeLabel(QString("%1  \u2192  %2").arg(fmtDate(b.checkIn), fmtDate(b.checkOut)), "h2"));
    in->addWidget(makeLabel(QString("%1 night%2").arg(b.nights).arg(b.nights == 1 ? "" : "s"), "muted"));
    in->addSpacing(4);
    in->addWidget(makeCaps("ROOM", "field"));
    in->addWidget(makeLabel(QString("%1 x %2  \u00b7  %3").arg(b.rooms).arg(qs(h.rooms[b.roomType].name), qs(b.guestName)), "h2"));
    in->addSpacing(4);
    in->addWidget(makeCaps("BOOKING CODE", "field"));
    in->addWidget(makeLabel(qs(b.code), "pnrBig"));
    in->addWidget(makeLabel("Total: " + money(b.total), "muted"));
    hotelDoneLayout_->addWidget(card);
    hotelDoneLayout_->addStretch();

    QPushButton* mine = makeButton("View my bookings", "cta");
    connect(mine, &QPushButton::clicked, this, [this]() { buildBookingsPage(); pages_->setCurrentIndex(PBookings); });
    hotelDoneLayout_->addWidget(mine);
    QPushButton* more = makeButton("Back to hotels", "outline");
    connect(more, &QPushButton::clicked, this, [this]() { pages_->setCurrentIndex(PHotels); });
    hotelDoneLayout_->addWidget(more);
}
