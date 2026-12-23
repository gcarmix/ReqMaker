// Office-style command bar: a File button, tabs, and one panel of buttons per tab.
#pragma once
#include <QList>
#include <QWidget>

class QAction;
class QButtonGroup;
class QHBoxLayout;
class QMenu;
class QStackedWidget;

namespace rm {

class Ribbon : public QWidget {
    Q_OBJECT
public:
    Ribbon(QMenu *fileMenu, const QList<QAction *> &quickActions, QWidget *parent = nullptr);
    int addTab(const QString &title);
    void addLarge(int tab, const QList<QAction *> &actions); // icon above the text
    void addSmall(int tab, const QList<QAction *> &actions); // stacked in one column, three at most
    void addSeparator(int tab);
    void setCurrentTab(int tab);

private:
    QHBoxLayout *panel(int tab) const;

    QHBoxLayout *m_tabBar;
    QButtonGroup *m_tabs;
    QStackedWidget *m_panels;
};

} // namespace rm
