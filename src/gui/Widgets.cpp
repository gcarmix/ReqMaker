#include "Widgets.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace rm {

ComboBox::ComboBox(const Choices &choices, QWidget *parent) : QComboBox(parent)
{
    for (const Choice &c : choices)
        addItem(c.label, c.key);
    setFocusPolicy(Qt::StrongFocus);
    setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    setMinimumContentsLength(12);
}

void ComboBox::wheelEvent(QWheelEvent *event)
{
    if (hasFocus())
        QComboBox::wheelEvent(event);
    else
        event->ignore();
}

QPlainTextEdit *makeTextEdit(int visibleLines, const QString &placeholder)
{
    auto *edit = new QPlainTextEdit;
    edit->setTabChangesFocus(true);
    edit->setPlaceholderText(placeholder);
    edit->setMinimumHeight(QFontMetrics(edit->font()).lineSpacing() * visibleLines + 14);
    return edit;
}

// ---- TableModel

void TableModel::setTable(const Table &table)
{
    if (table.headers == m_table.headers && table.rows.size() == m_table.rows.size() && !table.rows.isEmpty()) {
        m_table = table;
        emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1));
        return;
    }
    beginResetModel();
    m_table = table;
    endResetModel();
}

int TableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_table.rows.size();
}

int TableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_table.headers.size();
}

QVariant TableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const QString &text = m_table.rows[index.row()][index.column()];
    if (role == Qt::DisplayRole)
        return text;
    if (role == Qt::ToolTipRole && text.size() > 20)
        return QStringLiteral("<qt>%1</qt>").arg(text.left(1500).toHtmlEscaped().replace(u'\n', QLatin1String("<br>")));
    return {};
}

QVariant TableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    return orientation == Qt::Horizontal ? QVariant(m_table.headers.value(section)) : QVariant(section + 1);
}

// ---- TableFilter

TableFilter::TableFilter(QObject *parent) : QSortFilterProxyModel(parent)
{
    // While the user types in the editor the edited row must not move or vanish.
    setDynamicSortFilter(false);
}

void TableFilter::setSearch(const QString &text)
{
    m_search = text.trimmed();
    invalidate();
}

void TableFilter::setExact(int column, const QString &value)
{
    m_column = column;
    m_value = value;
    invalidate();
}

bool TableFilter::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    const QAbstractItemModel *m = sourceModel();
    if (!m_value.isEmpty() && m->index(row, m_column, parent).data().toString() != m_value)
        return false;
    if (m_search.isEmpty())
        return true;
    for (int c = 0; c < m->columnCount(parent); ++c)
        if (m->index(row, c, parent).data().toString().contains(m_search, Qt::CaseInsensitive))
            return true;
    return false;
}

bool TableFilter::lessThan(const QModelIndex &a, const QModelIndex &b) const
{
    return idLess(a.data().toString(), b.data().toString());
}

// ---- ItemTable

ItemTable::ItemTable(QWidget *parent) : QTableView(parent), m_model(new TableModel(this)), m_filter(new TableFilter(this))
{
    m_filter->setSourceModel(m_model);
    setModel(m_filter);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setAlternatingRowColors(true);
    setWordWrap(false);
    setTabKeyNavigation(false);
    verticalHeader()->hide();
    horizontalHeader()->setHighlightSections(false);
    horizontalHeader()->setSortIndicatorShown(true);
    sortByColumn(0, Qt::AscendingOrder);
    setSortingEnabled(true);
    connect(selectionModel(), &QItemSelectionModel::currentRowChanged, this, [this] {
        if (!m_updating)
            emit currentIdChanged(currentId());
    });
    connect(this, &QTableView::doubleClicked, this, [this] { emit idActivated(currentId()); });
}

void ItemTable::setTable(const Table &table)
{
    const QString before = currentId();
    {
        const QScopedValueRollback<bool> guard(m_updating, true);
        const bool newColumns = table.headers != m_model->table().headers;
        const bool reset = newColumns || table.rows.size() != m_model->table().rows.size();
        m_model->setTable(table);
        if (newColumns) {
            const int unit = fontMetrics().averageCharWidth();
            for (int c = 0; c < table.headers.size(); ++c)
                setColumnWidth(c, qMax(unit * (c < table.widths.size() ? table.widths[c] : 14),
                                       horizontalHeader()->sectionSizeHint(c)));
        }
        if (reset) {
            m_filter->invalidate();
            m_filter->sort(horizontalHeader()->sortIndicatorSection(), horizontalHeader()->sortIndicatorOrder());
            if (!before.isEmpty())
                selectId(before);
        }
    }
    if (currentId() != before)
        emit currentIdChanged(currentId());
}

QString ItemTable::currentId() const
{
    const QModelIndex i = currentIndex();
    return i.isValid() ? i.siblingAtColumn(0).data().toString() : QString();
}

bool ItemTable::selectId(const QString &id)
{
    for (int row = 0; row < m_filter->rowCount(); ++row) {
        const QModelIndex i = m_filter->index(row, 0);
        if (i.data().toString() == id) {
            setCurrentIndex(i);
            scrollTo(i);
            return true;
        }
    }
    return false;
}

// ---- LinkList

LinkList::LinkList(const QString &title, bool editable, QWidget *parent)
    : QWidget(parent), m_top(new QHBoxLayout), m_title(new QLabel), m_list(new QListWidget), m_caption(title)
{
    m_top->addWidget(m_title, 1);
    if (editable) {
        auto *button = new QPushButton(tr("Edit links…"));
        connect(button, &QPushButton::clicked, this, &LinkList::editRequested);
        m_top->addWidget(button);
    }
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 4, 0, 0);
    layout->addLayout(m_top);
    layout->addWidget(m_list);
    m_list->setFixedHeight(fontMetrics().lineSpacing() * 4 + 10);
    m_list->setToolTip(tr("Double-click to open"));
    connect(m_list, &QListWidget::itemActivated, this,
            [this](QListWidgetItem *item) { emit navigate(item->data(Qt::UserRole).toString()); });
}

void LinkList::addButton(const QString &text, const QString &toolTip)
{
    auto *button = new QPushButton(text);
    button->setToolTip(toolTip);
    connect(button, &QPushButton::clicked, this, &LinkList::addRequested);
    m_top->insertWidget(1, button);
}

void LinkList::setLinks(const Project &p, const QStringList &ids)
{
    m_title->setText(QStringLiteral("%1 (%2)").arg(m_caption).arg(ids.size()));
    m_list->clear();
    for (const QString &id : ids) {
        auto *item = new QListWidgetItem(itemLabel(p, id), m_list);
        item->setData(Qt::UserRole, id);
    }
}

QString itemLabel(const Project &p, const QString &id)
{
    QString title;
    if (const Requirement *r = p.requirement(id))
        title = r->title.isEmpty() ? r->text.simplified().left(80) : r->title;
    else if (const TestCase *t = p.test(id))
        title = t->title;
    return title.isEmpty() ? id : id + QStringLiteral("  ") + title;
}

} // namespace rm
