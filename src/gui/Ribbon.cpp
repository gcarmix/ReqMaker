#include "Ribbon.h"

#include <QAction>
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>

namespace rm {

namespace {

QToolButton *makeButton(QAction *action, Qt::ToolButtonStyle style, int iconSize)
{
    auto *b = new QToolButton;
    b->setObjectName(QStringLiteral("ribbonButton"));
    b->setDefaultAction(action);
    b->setToolButtonStyle(style);
    b->setIconSize({iconSize, iconSize});
    // Taking the focus on click makes the editors commit what is being typed.
    b->setFocusPolicy(Qt::StrongFocus);
    return b;
}

} // namespace

Ribbon::Ribbon(QMenu *fileMenu, const QList<QAction *> &quickActions, QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("ribbon"));
    setAttribute(Qt::WA_StyledBackground);
    auto *top = new QWidget;
    top->setObjectName(QStringLiteral("ribbonTop"));
    top->setAttribute(Qt::WA_StyledBackground);
    auto *topLayout = new QHBoxLayout(top);
    topLayout->setContentsMargins(6, 3, 10, 0);
    auto *file = new QPushButton(tr("&File"));
    file->setObjectName(QStringLiteral("fileButton"));
    file->setMenu(fileMenu);
    topLayout->addWidget(file);
    m_tabBar = new QHBoxLayout;
    m_tabBar->setSpacing(0);
    topLayout->addLayout(m_tabBar);
    topLayout->addStretch(1);
    for (QAction *a : quickActions)
        topLayout->addWidget(makeButton(a, Qt::ToolButtonIconOnly, 18));

    m_tabs = new QButtonGroup(this);
    m_panels = new QStackedWidget;
    m_panels->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(top);
    layout->addWidget(m_panels);
    connect(m_tabs, &QButtonGroup::idClicked, m_panels, &QStackedWidget::setCurrentIndex);
}

int Ribbon::addTab(const QString &title)
{
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("ribbonPanel"));
    content->setAttribute(Qt::WA_StyledBackground);
    auto *row = new QHBoxLayout(content);
    row->setContentsMargins(6, 4, 6, 5);
    row->setSpacing(4);
    row->addStretch(1);
    const int index = m_panels->addWidget(content);

    auto *tab = new QToolButton;
    tab->setObjectName(QStringLiteral("ribbonTab"));
    tab->setText(title);
    tab->setCheckable(true);
    tab->setChecked(index == 0);
    tab->setFocusPolicy(Qt::TabFocus);
    m_tabs->addButton(tab, index);
    m_tabBar->addWidget(tab);
    return index;
}

QHBoxLayout *Ribbon::panel(int tab) const
{
    return static_cast<QHBoxLayout *>(m_panels->widget(tab)->layout());
}

void Ribbon::addLarge(int tab, const QList<QAction *> &actions)
{
    for (QAction *a : actions) {
        auto *b = makeButton(a, Qt::ToolButtonTextUnderIcon, 32);
        b->setMinimumWidth(62);
        panel(tab)->insertWidget(panel(tab)->count() - 1, b);
    }
}

void Ribbon::addSmall(int tab, const QList<QAction *> &actions)
{
    auto *column = new QVBoxLayout;
    column->setSpacing(0);
    for (QAction *a : actions) {
        auto *b = makeButton(a, Qt::ToolButtonTextBesideIcon, 18);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        column->addWidget(b);
    }
    column->addStretch(1);
    panel(tab)->insertLayout(panel(tab)->count() - 1, column);
}

void Ribbon::addSeparator(int tab)
{
    auto *line = new QFrame;
    line->setObjectName(QStringLiteral("ribbonLine"));
    line->setFixedWidth(1);
    panel(tab)->insertWidget(panel(tab)->count() - 1, line);
}

void Ribbon::setCurrentTab(int tab)
{
    m_tabs->button(tab)->setChecked(true);
    m_panels->setCurrentIndex(tab);
}

} // namespace rm
