#include "TracePage.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QVBoxLayout>

namespace rm {

namespace {

struct View {
    const char *label;
    Table (*build)(const Project &, const QString &);
};

const View kViews[] = {
    {QT_TRANSLATE_NOOP("rm::TracePage", "Traceability matrix: requirement → derived requirements and tests"), forwardMatrix},
    {QT_TRANSLATE_NOOP("rm::TracePage", "Reverse traceability matrix: requirement → source requirements"), reverseMatrix},
    {QT_TRANSLATE_NOOP("rm::TracePage", "Reverse traceability matrix: test → verified requirements"), testReverseMatrix},
    {QT_TRANSLATE_NOOP("rm::TracePage", "Grid: requirements × derived requirements"), derivedGrid},
    {QT_TRANSLATE_NOOP("rm::TracePage", "Grid: requirements × tests"), testGrid},
};

} // namespace

TracePage::TracePage(Project &project, QWidget *parent) : Page(project, parent)
{
    m_view = new ComboBox;
    for (const View &v : kViews)
        m_view->addItem(tr(v.label));
    auto *search = new QLineEdit;
    search->setPlaceholderText(tr("Search…"));
    search->setObjectName(QStringLiteral("search"));
    search->setClearButtonEnabled(true);
    m_table = new ItemTable;
    m_table->setWordWrap(true);
    auto *bar = new QHBoxLayout;
    bar->addWidget(m_view, 2);
    bar->addWidget(search, 1);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(bar);
    layout->addWidget(m_table, 1);
    connect(m_view, &QComboBox::currentIndexChanged, this, &TracePage::refresh);
    connect(search, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_table->filter()->setSearch(text);
        m_table->resizeRowsToContents();
    });
    connect(m_table, &ItemTable::idActivated, this, &Page::navigate);
}

void TracePage::refresh()
{
    m_table->setTable(kViews[m_view->currentIndex()].build(m_project, m_scope));
    m_table->resizeRowsToContents();
}

ChecksPage::ChecksPage(Project &project, QWidget *parent) : Page(project, parent)
{
    m_summary = new QLabel;
    m_table = new ItemTable;
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_summary);
    layout->addWidget(m_table, 1);
    m_table->horizontalHeader()->setStretchLastSection(true);
    connect(m_table, &ItemTable::idActivated, this, &Page::navigate);
}

void ChecksPage::refresh()
{
    Table t{tr("Checks"), {tr("Item"), tr("Finding")}, {}, {18, 80}};
    for (const Finding &f : checkProject(m_project, m_scope))
        t.rows << QStringList{f.item, f.message};
    m_summary->setText(t.rows.isEmpty() ? tr("No problems found.")
                                        : tr("%n finding(s). Double-click one to open the item.", nullptr, t.rows.size()));
    m_table->setTable(t);
}

} // namespace rm
