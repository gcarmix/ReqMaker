#include "Theme.h"

#include <QApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QStyleFactory>

namespace rm {

namespace {

// All drawing happens on a 32 x 32 grid.
class Artist {
public:
    Artist(QPainter &p, bool dark)
        : p(p), ink(dark ? QColor(0xcf, 0xe2, 0xff) : QColor(0x4a, 0x4a, 0x4a)),
          accent(dark ? QColor(0x5c, 0xa8, 0xff) : QColor(0x1f, 0x6f, 0xd6)), paper(dark ? QColor(0x24, 0x48, 0x74) : Qt::white)
    {
    }

    void draw(Glyph g)
    {
        switch (g) {
        case Glyph::NewFile: sheet(); badge(color::blue), plus(); break;
        case Glyph::Open:
            fill(accent);
            p.drawRoundedRect(QRectF(3, 7, 12, 8), 2, 2);
            p.drawRoundedRect(QRectF(3, 10, 26, 16), 2, 2);
            break;
        case Glyph::Save:
            fill(QColor(0x1b, 0x4f, 0x9c));
            p.drawRoundedRect(QRectF(4, 4, 24, 24), 3, 3);
            fill(Qt::white);
            p.drawRect(QRectF(10, 5, 12, 8));
            p.drawRect(QRectF(9, 17, 14, 11));
            break;
        case Glyph::Undo: curvedArrow(); break;
        case Glyph::Redo:
            p.translate(32, 0);
            p.scale(-1, 1);
            curvedArrow();
            break;
        case Glyph::Quit: cross(QPointF(16, 16), 8, ink); break;
        case Glyph::Info: sheet(), badge(color::blue), info(); break;
        case Glyph::Structure: tree(); break;
        case Glyph::ComponentAdd: tree(), badge(color::blue), plus(); break;
        case Glyph::ComponentEdit: tree(), pencil(); break;
        case Glyph::ComponentDelete: tree(), badge(color::red), cross(QPointF(24, 24), 3, Qt::white); break;
        case Glyph::Requirement: sheet(), textLines(); break;
        case Glyph::RequirementAdd: sheet(), textLines(), badge(color::blue), plus(); break;
        case Glyph::Test: flask(); break;
        case Glyph::TestAdd: flask(), badge(color::blue), plus(); break;
        case Glyph::Duplicate: sheet(-3, -2), sheet(4, 3); break;
        case Glyph::Delete: sheet(), textLines(), badge(color::red), cross(QPointF(24, 24), 3, Qt::white); break;
        case Glyph::TraceUp:
            box(3, 21, 11, 8, ink), box(18, 3, 11, 8, accent);
            stroke(ink, 2);
            p.drawPolyline(QPolygonF{{8.5, 20}, {8.5, 7}, {15, 7}});
            p.drawPolyline(QPolygonF{{12, 3.5}, {15.5, 7}, {12, 10.5}});
            break;
        case Glyph::LinkTest:
            stroke(ink, 2.6);
            p.save();
            p.translate(16, 16);
            p.rotate(-45);
            p.drawRoundedRect(QRectF(-14, -4.5, 16, 9), 4.5, 4.5);
            p.setPen(QPen(accent, 2.6));
            p.drawRoundedRect(QRectF(-2, -4.5, 16, 9), 4.5, 4.5);
            p.restore();
            break;
        case Glyph::Draft: sheet(), textLines(), pencil(); break;
        case Glyph::Reviewed:
            sheet(), textLines();
            fill(Qt::white);
            stroke(accent, 2.6, true);
            p.drawEllipse(QPointF(21, 20), 5.5, 5.5);
            p.drawLine(QPointF(25, 24), QPointF(29, 28));
            break;
        case Glyph::Approved:
        case Glyph::Passed: disc(color::green), tick(QPointF(16, 16), 1.0, Qt::white); break;
        case Glyph::NotRun: disc(color::grey), dash(); break;
        case Glyph::Failed: disc(color::red), cross(QPointF(16, 16), 5, Qt::white); break;
        case Glyph::Blocked:
            disc(color::amber);
            fill(Qt::white);
            p.drawRect(QRectF(11, 10, 3.6, 12));
            p.drawRect(QRectF(17.4, 10, 3.6, 12));
            break;
        case Glyph::Verify: clipboard(), tick(QPointF(16, 18), 0.95, color::green); break;
        case Glyph::RecordEdit: clipboard(), pencil(); break;
        case Glyph::RecordDelete: clipboard(), badge(color::red), cross(QPointF(24, 24), 3, Qt::white); break;
        case Glyph::Report: sheet(), textLines(), badge(color::green), tick(QPointF(24, 24), 0.55, Qt::white); break;
        case Glyph::Matrix:
            fill(paper);
            stroke(ink, 1.8, true);
            p.drawRoundedRect(QRectF(4, 5, 24, 22), 2, 2);
            p.drawLine(QPointF(4, 12), QPointF(28, 12));
            p.drawLine(QPointF(4, 19.5), QPointF(28, 19.5));
            p.drawLine(QPointF(12, 5), QPointF(12, 27));
            p.drawLine(QPointF(20, 5), QPointF(20, 27));
            fill(accent);
            for (const QPointF &c : {QPointF(16, 15.8), QPointF(24, 15.8), QPointF(16, 23.3)})
                p.drawEllipse(c, 2.2, 2.2);
            break;
        case Glyph::Specification:
            sheet(-4, 0), sheet(4, 0);
            fill(accent);
            p.drawRect(QRectF(13, 8, 13, 3));
            p.drawRect(QRectF(13, 14, 13, 1.8));
            p.drawRect(QRectF(13, 18, 13, 1.8));
            p.drawRect(QRectF(13, 22, 8, 1.8));
            break;
        case Glyph::Checks:
            for (int i = 0; i < 3; ++i) {
                tick(QPointF(7.5, 7.5 + i * 8.5), 0.5, accent);
                stroke(ink, 2.4);
                p.drawLine(QPointF(14, 7.5 + i * 8.5), QPointF(28, 7.5 + i * 8.5));
            }
            break;
        case Glyph::Excel: office(QColor(0x1a, 0x7f, 0x43), QStringLiteral("X")); break;
        case Glyph::Word: office(QColor(0x1f, 0x56, 0xb0), QStringLiteral("W")); break;
        }
    }

private:
    void fill(const QColor &c)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(c);
    }
    void stroke(const QColor &c, qreal width, bool keepBrush = false)
    {
        p.setPen(QPen(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (!keepBrush)
            p.setBrush(Qt::NoBrush);
    }
    void sheet(qreal dx = 0, qreal dy = 0)
    {
        QPainterPath path;
        path.addPolygon(QPolygonF{{7, 3}, {19, 3}, {25, 9}, {25, 29}, {7, 29}, {7, 3}});
        path.translate(dx, dy);
        p.setBrush(paper);
        stroke(ink, 2, true);
        p.save();
        if (dx != 0) { // two sheets side by side need more room
            p.translate(16, 16);
            p.scale(0.86, 0.86);
            p.translate(-16, -16);
        }
        p.drawPath(path);
        p.restore();
    }
    void textLines()
    {
        stroke(accent, 2);
        for (const qreal y : {13.0, 18.0, 23.0})
            p.drawLine(QPointF(11, y), QPointF(21, y));
    }
    void box(qreal x, qreal y, qreal w, qreal h, const QColor &c)
    {
        fill(c);
        p.drawRoundedRect(QRectF(x, y, w, h), 1.5, 1.5);
    }
    void tree()
    {
        stroke(ink, 1.8);
        p.drawPolyline(QPolygonF{{6, 20}, {6, 16}, {26, 16}, {26, 20}});
        p.drawLine(QPointF(16, 11), QPointF(16, 20));
        box(10, 4, 12, 8, accent);
        for (const qreal x : {2.0, 12.0, 22.0})
            box(x, 20, 8, 7, accent);
    }
    void flask()
    {
        QPainterPath glass;
        glass.addPolygon(QPolygonF{{12, 4}, {12, 12}, {5, 25}, {7, 28}, {25, 28}, {27, 25}, {20, 12}, {20, 4}});
        fill(paper);
        p.drawPath(glass);
        fill(accent);
        p.drawPolygon(QPolygonF{{9.3, 18}, {5.5, 25}, {7, 28}, {25, 28}, {26.5, 25}, {22.7, 18}});
        stroke(ink, 2);
        p.drawPath(glass);
        p.drawLine(QPointF(10, 4), QPointF(22, 4));
    }
    void clipboard()
    {
        fill(paper);
        stroke(ink, 2, true);
        p.drawRoundedRect(QRectF(5, 5, 22, 24), 2.5, 2.5);
        fill(accent);
        p.drawRoundedRect(QRectF(11, 2.5, 10, 6), 1.5, 1.5);
    }
    void pencil()
    {
        p.save();
        p.translate(22, 22);
        p.rotate(45);
        fill(color::amber);
        p.drawRect(QRectF(-2.6, -9, 5.2, 12));
        fill(QColor(0x4a, 0x4a, 0x4a));
        p.drawPolygon(QPolygonF{{-2.6, 3}, {2.6, 3}, {0, 8}});
        p.restore();
    }
    void badge(const QColor &c)
    {
        p.setBrush(c);
        stroke(Qt::white, 1.5, true);
        p.drawEllipse(QPointF(24, 24), 7, 7);
    }
    void plus()
    {
        stroke(Qt::white, 2);
        p.drawLine(QPointF(24, 20.5), QPointF(24, 27.5));
        p.drawLine(QPointF(20.5, 24), QPointF(27.5, 24));
    }
    void info()
    {
        stroke(Qt::white, 2.2);
        p.drawLine(QPointF(24, 23.5), QPointF(24, 27.5));
        p.drawPoint(QPointF(24, 20.3));
    }
    void curvedArrow()
    {
        stroke(ink, 3);
        QPainterPath path(QPointF(6, 11));
        path.lineTo(19, 11);
        path.cubicTo(30, 11, 30, 26, 19, 26);
        path.lineTo(12, 26);
        p.drawPath(path);
        p.drawPolyline(QPolygonF{{12, 4.5}, {5.5, 11}, {12, 17.5}});
    }
    void disc(const QColor &c)
    {
        fill(c);
        p.drawEllipse(QPointF(16, 16), 12, 12);
    }
    void dash()
    {
        stroke(Qt::white, 3);
        p.drawLine(QPointF(11, 16), QPointF(21, 16));
    }
    void tick(const QPointF &c, qreal scale, const QColor &col)
    {
        stroke(col, scale < 1 ? 2.4 : 3.2);
        p.drawPolyline(QPolygonF{c + QPointF(-6, 0.5) * scale, c + QPointF(-1.5, 5) * scale, c + QPointF(6, -4.5) * scale});
    }
    void cross(const QPointF &c, qreal r, const QColor &col)
    {
        stroke(col, r < 4 ? 2 : 3);
        p.drawLine(c + QPointF(-r, -r), c + QPointF(r, r));
        p.drawLine(c + QPointF(r, -r), c + QPointF(-r, r));
    }
    void office(const QColor &c, const QString &letter)
    {
        sheet(3, 0);
        box(2, 9, 16, 15, c);
        QFont f = p.font();
        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(QRectF(2, 9, 16, 15), Qt::AlignCenter, letter);
    }

    QPainter &p;
    QColor ink, accent, paper;
};

class GlyphEngine : public QIconEngine {
public:
    GlyphEngine(Glyph g, bool dark) : m_glyph(g), m_dark(dark) {}
    QIconEngine *clone() const override { return new GlyphEngine(m_glyph, m_dark); }
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        if (mode == QIcon::Disabled)
            painter->setOpacity(painter->opacity() * 0.3);
        const qreal side = qMin(rect.width(), rect.height());
        painter->translate(rect.x() + (rect.width() - side) / 2, rect.y() + (rect.height() - side) / 2);
        painter->scale(side / 32, side / 32);
        Artist(*painter, m_dark).draw(m_glyph);
        painter->restore();
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap pm(size);
        pm.fill(Qt::transparent);
        QPainter painter(&pm);
        paint(&painter, QRect(QPoint(), size), mode, state);
        return pm;
    }

private:
    Glyph m_glyph;
    bool m_dark;
};

const char *kStyleSheet = R"(
QWidget#ribbon { background: #f3f7fb; }
QWidget#ribbonTop { background: white; }
QWidget#ribbonPanel { background: #f3f7fb; border-bottom: 1px solid #e3e8ef; }
QPushButton#fileButton { background: #174c9b; color: white; font-weight: bold; border: none; border-radius: 4px; padding: 5px 24px; }
QPushButton#fileButton:hover, QPushButton#fileButton:pressed, QPushButton#fileButton:focus { background: #1f62c8; }
QPushButton#fileButton::menu-indicator { image: none; width: 0; }
QToolButton#ribbonTab { background: transparent; border: none; border-bottom: 3px solid transparent; padding: 5px 14px 3px 14px; color: #44546a; }
QToolButton#ribbonTab:hover { color: #1f62c8; }
QToolButton#ribbonTab:focus { background: #eef4fc; }
QToolButton#ribbonTab:checked { color: #1f62c8; border-bottom-color: #1f62c8; }
QToolButton#ribbonButton { background: transparent; border: 1px solid transparent; border-radius: 4px; padding: 4px 7px; color: #222; }
QToolButton#ribbonButton:hover { background: #e0ebf8; }
QToolButton#ribbonButton:focus { border-color: #9dbde9; }
QToolButton#ribbonButton:pressed, QToolButton#ribbonButton:checked { background: #cfe0f6; border-color: #9dbde9; }
QToolButton#ribbonButton:disabled { color: #a9b0ba; }
QFrame#ribbonLine { background: #d5dde8; border: none; }

QWidget#navigation { background: #17304f; }
QToolButton#navButton { background: transparent; color: #dbe6f5; border: 1px solid transparent; border-radius: 5px; padding: 5px 0; }
QToolButton#navButton:hover { background: #234468; }
QToolButton#navButton:focus { border-color: #7fb0ee; }
QToolButton#navButton:checked { background: #2f5f98; color: white; }

QStatusBar { background: #f1f1f1; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: #555; padding: 0 10px; }

QTreeView#structureTree { background: white; border: none; border-right: 1px solid #e3e8ef; }
QTreeView#structureTree::item { padding: 5px 2px; }
QTreeView#structureTree::item:selected { background: #e0ebf8; color: #1c1c1c; }
QTableView { background: white; border: 1px solid #d3d8e0; border-radius: 4px; gridline-color: #e8ebf0;
             selection-background-color: #dce8f9; selection-color: #1c1c1c; }
QHeaderView { background: #eaf0fa; }
QHeaderView::section { background: #eaf0fa; color: #33415c; border: none; border-right: 1px solid #d3d8e0;
                       border-bottom: 1px solid #d3d8e0; padding: 6px; font-weight: bold; }
QListWidget { background: white; border: 1px solid #d3d8e0; border-radius: 4px;
              selection-background-color: #dce8f9; selection-color: #1c1c1c; }
QLineEdit, QPlainTextEdit { background: white; border: 1px solid #d3d8e0; border-radius: 4px; padding: 3px; }
QLineEdit:focus, QPlainTextEdit:focus { border: 1px solid #1f62c8; }
QLineEdit:disabled, QPlainTextEdit:disabled { background: #f4f5f7; }
QComboBox QLineEdit { border: none; }
QPushButton { background: white; border: 1px solid #c4ccd8; border-radius: 4px; padding: 5px 14px; }
QPushButton:hover { background: #eaf2fc; border-color: #9dbde9; }
QPushButton:focus { border-color: #1f62c8; }
QPushButton:pressed { background: #cfe0f6; }
QPushButton:default { background: #1f62c8; border-color: #1f62c8; color: white; }
QPushButton:disabled { background: #f4f5f7; border-color: #dfe3e9; color: #a9b0ba; }
QSplitter::handle { background: transparent; }
)";

} // namespace

void applyTheme(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette p;
    const QColor text(0x1c, 0x1c, 0x1c), faded(0xa0, 0xa6, 0xb0);
    p.setColor(QPalette::Window, color::canvas);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, Qt::white);
    p.setColor(QPalette::AlternateBase, QColor(0xf7, 0xf9, 0xfc));
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::PlaceholderText, QColor(0x78, 0x80, 0x8c));
    p.setColor(QPalette::Button, QColor(0xf6, 0xf8, 0xfb));
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::ToolTipBase, Qt::white);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Highlight, color::blue);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, color::blue);
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, faded);
    app.setPalette(p);
    app.setStyleSheet(QString::fromLatin1(kStyleSheet));
}

QIcon glyph(Glyph g, bool onDark)
{
    return QIcon(new GlyphEngine(g, onDark));
}

} // namespace rm
