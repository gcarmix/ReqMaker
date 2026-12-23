#include "StructurePage.h"
#include "Theme.h"

#include <QContextMenuEvent>
#include <QGraphicsItem>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QVBoxLayout>
#include <functional>

namespace rm {

namespace {

constexpr qreal kWidth = 200, kHeight = 54;
constexpr qreal kIndent = 24, kColumnGap = 32, kRowGap = 14, kTrunk = 46;
constexpr int kMinZoom = 50, kMaxZoom = 200;
constexpr int kCodeRole = 0;

class Card : public QGraphicsItem {
public:
    Card(const Project &p, const Component &c, bool selected)
        : m_code(c.code), m_name(c.name), m_root(c.parent.isEmpty()), m_branch(c.canHaveChildren()), m_selected(selected)
    {
        const VerificationSummary s = verificationSummary(p, c.code);
        const int percent = s.requirements ? 100 * s.verified / s.requirements : 0;
        m_data = QObject::tr("%1 req. · %2%").arg(s.requirements).arg(percent);
        m_strip = m_root            ? color::navy
            : s.failed              ? color::red
            : s.requirements && s.verified == s.requirements ? color::green
                                    : color::grey;
        QString tip = QObject::tr("%1: %2\n%3 of %4 requirements verified by passed tests")
                          .arg(labelOf(componentKinds(), c.kind), c.name)
                          .arg(s.verified).arg(s.requirements);
        if (s.failed)
            tip += u'\n' + QObject::tr("%1 with a failed test").arg(s.failed);
        setToolTip(tip);
        setData(kCodeRole, c.code);
    }

    QRectF boundingRect() const override { return {-2, -2, kWidth + 4, kHeight + 4}; }

    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        p->setRenderHint(QPainter::Antialiasing);
        const QRectF r(0, 0, kWidth, kHeight);
        p->setPen(m_selected ? QPen(m_root ? color::navy : color::blue, 2.5) : QPen(color::border, 1.4));
        p->setBrush(m_root ? color::blue : m_branch ? QColor(0xea, 0xf0, 0xfb) : QColor(Qt::white));
        p->drawRoundedRect(r, 4, 4);
        p->setPen(Qt::NoPen);
        p->setBrush(m_strip);
        p->drawRoundedRect(QRectF(1, 1, 6, kHeight - 2), 2, 2);

        QFont small = p->font(), big = small;
        small.setPixelSize(11);
        big.setPixelSize(13);
        big.setBold(m_root || m_branch);
        const QRectF top(14, 5, kWidth - 22, 17), bottom(14, 25, kWidth - 22, 22);
        p->setFont(small);
        p->setPen(m_root ? QColor(0xd5, 0xe4, 0xfb) : QColor(0x55, 0x5b, 0x66));
        p->drawText(top, Qt::AlignRight | Qt::AlignVCenter, m_data);
        const qreal room = top.width() - QFontMetricsF(small).horizontalAdvance(m_data) - 8;
        p->drawText(top, Qt::AlignLeft | Qt::AlignVCenter, QFontMetricsF(small).elidedText(m_code, Qt::ElideRight, room));
        p->setFont(big);
        p->setPen(m_root ? QColor(Qt::white) : QColor(0x1c, 0x1c, 0x1c));
        p->drawText(bottom, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetricsF(big).elidedText(m_name, Qt::ElideRight, bottom.width()));
    }

private:
    QString m_code, m_name, m_data;
    bool m_root, m_branch, m_selected;
    QColor m_strip;
};

} // namespace

StructureView::StructureView(QWidget *parent) : QGraphicsView(parent)
{
    setScene(new QGraphicsScene(this));
    setFrameShape(QFrame::NoFrame);
    setBackgroundBrush(color::canvas);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setRenderHint(QPainter::Antialiasing);
}

void StructureView::setProject(const Project &p, const QString &selected)
{
    m_selected = selected;
    m_order.clear();
    scene()->clear();
    const QString root = p.childComponents({}).value(0);
    if (root.isEmpty())
        return;

    const QPen pen(color::line, 1.4);
    QGraphicsItem *current = nullptr;
    qreal bottom = 0;
    const auto place = [&](const QString &code, qreal x, qreal y) {
        auto *card = new Card(p, *p.component(code), code == selected);
        card->setPos(x, y);
        scene()->addItem(card);
        if (code == selected)
            current = card;
        bottom = qMax(bottom, y + kHeight);
    };
    const auto line = [&](qreal x1, qreal y1, qreal x2, qreal y2) { scene()->addLine(x1, y1, x2, y2, pen)->setZValue(-1); };

    // The children of the system form columns; everything below them is stacked and indented.
    const QStringList columns = p.childComponents(root);
    m_order << root;
    qreal x = 0;
    qreal first = 0, last = 0;
    const qreal columnTop = kHeight + kTrunk, bar = kHeight + kTrunk / 2;
    for (const QString &column : columns) {
        qreal nextY = columnTop;
        int deepest = 0;
        const std::function<void(const QString &, int)> stack = [&](const QString &code, int depth) {
            const qreal left = x + depth * kIndent, y = nextY;
            m_order << code;
            place(code, left, y);
            deepest = qMax(deepest, depth);
            nextY += kHeight + kRowGap;
            qreal lastChild = 0;
            for (const QString &child : p.childComponents(code)) {
                lastChild = nextY + kHeight / 2;
                line(left + kIndent / 2, lastChild, left + kIndent, lastChild);
                stack(child, depth + 1);
            }
            if (lastChild > 0)
                line(left + kIndent / 2, y + kHeight, left + kIndent / 2, lastChild);
        };
        stack(column, 0);
        const qreal centre = x + kWidth / 2;
        line(centre, bar, centre, columnTop);
        if (column == columns.first())
            first = centre;
        last = centre;
        x += kWidth + deepest * kIndent + kColumnGap;
    }
    const qreal middle = columns.isEmpty() ? kWidth / 2 : (first + last) / 2;
    place(root, middle - kWidth / 2, 0);
    if (!columns.isEmpty()) {
        line(middle, kHeight, middle, bar);
        line(first, bar, last, bar);
    }
    scene()->setSceneRect(QRectF(0, 0, qMax(x - kColumnGap, kWidth), bottom).adjusted(-24, -24, 24, 24));
    if (current)
        ensureVisible(current, 10, 10);
}

void StructureView::setZoom(int percent)
{
    m_zoom = qBound(kMinZoom, percent, kMaxZoom);
    setTransform(QTransform::fromScale(m_zoom / 100.0, m_zoom / 100.0));
}

QString StructureView::codeAt(const QPoint &pos) const
{
    for (const QGraphicsItem *item : items(pos))
        if (item->data(kCodeRole).isValid())
            return item->data(kCodeRole).toString();
    return {};
}

void StructureView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton || event->button() == Qt::RightButton)
        emit selected(codeAt(event->position().toPoint()));
}

void StructureView::mouseDoubleClickEvent(QMouseEvent *event)
{
    const QString code = codeAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && !code.isEmpty())
        emit activated(code);
}

void StructureView::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu::exec(actions(), event->globalPos(), nullptr, this);
}

void StructureView::keyPressEvent(QKeyEvent *event)
{
    const int at = m_order.indexOf(m_selected);
    switch (event->key()) {
    case Qt::Key_Up:
    case Qt::Key_Left:
        emit selected(m_order.value(qMax(0, at - 1)));
        break;
    case Qt::Key_Down:
    case Qt::Key_Right:
        emit selected(m_order.value(qMin(m_order.size() - 1, at + 1)));
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (at >= 0)
            emit activated(m_selected);
        break;
    default:
        QGraphicsView::keyPressEvent(event);
    }
}

void StructureView::wheelEvent(QWheelEvent *event)
{
    if (!(event->modifiers() & Qt::ControlModifier)) {
        QGraphicsView::wheelEvent(event);
        return;
    }
    if (event->angleDelta().y() != 0)
        emit zoomRequested(m_zoom + (event->angleDelta().y() > 0 ? 10 : -10));
    event->accept();
}

StructurePage::StructurePage(Project &project, QWidget *parent) : Page(project, parent), m_view(new StructureView)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_view);
}

void StructurePage::refresh()
{
    m_view->setProject(m_project, m_scope);
}

} // namespace rm
