// The system hierarchy drawn as linked cards.
#pragma once
#include "Widgets.h"

#include <QGraphicsView>

namespace rm {

class StructureView : public QGraphicsView {
    Q_OBJECT
public:
    explicit StructureView(QWidget *parent = nullptr);
    void setProject(const Project &p, const QString &selected);
    void setZoom(int percent);

signals:
    void selected(const QString &code); // empty when the background is clicked
    void activated(const QString &code);
    void zoomRequested(int percent);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    QString codeAt(const QPoint &pos) const;

    QStringList m_order; // codes from top to bottom, for the arrow keys
    QString m_selected;
    int m_zoom = 100;
};

class StructurePage : public Page {
    Q_OBJECT
public:
    explicit StructurePage(Project &project, QWidget *parent = nullptr);
    void refresh() override;
    StructureView *view() const { return m_view; }

private:
    StructureView *m_view;
};

} // namespace rm
