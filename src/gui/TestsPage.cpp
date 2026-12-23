#include "TestsPage.h"
#include "Dialogs.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSplitter>
#include <QVBoxLayout>

namespace rm {

TestsPage::TestsPage(Project &project, QWidget *parent) : Page(project, parent)
{
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search tests…"));
    m_search->setObjectName(QStringLiteral("search"));
    m_search->setClearButtonEnabled(true);
    auto *bar = new QHBoxLayout;
    bar->addWidget(m_search, 1);

    m_table = new ItemTable;
    m_editor = new QScrollArea;
    m_editor->setWidgetResizable(true);
    m_editor->setFrameShape(QFrame::NoFrame);
    m_editor->setWidget(buildEditor());
    auto *splitter = new QSplitter;
    splitter->addWidget(m_table);
    splitter->addWidget(m_editor);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setChildrenCollapsible(false);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(bar);
    layout->addWidget(splitter, 1);

    connect(m_search, &QLineEdit::textChanged, m_table->filter(), &TableFilter::setSearch);
    connect(m_table, &ItemTable::currentIdChanged, this, &TestsPage::load);
}

QWidget *TestsPage::buildEditor()
{
    auto *w = new QWidget;
    auto *form = new QFormLayout(w);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_id = new QLineEdit;
    m_title = new QLineEdit;
    m_component = new ComboBox;
    m_method = new ComboBox(verificationMethods());
    m_procedure = makeTextEdit(6);
    m_expected = makeTextEdit(4);
    m_status = new QLabel;
    m_status->setWordWrap(true);
    m_requirements = new LinkList(tr("Verified requirements"), true);
    form->addRow(tr("Identifier"), m_id);
    form->addRow(tr("Title"), m_title);
    form->addRow(tr("Method"), m_method);
    form->addRow(tr("Procedure"), m_procedure);
    form->addRow(tr("Expected result"), m_expected);
    form->addRow(tr("Latest result"), m_status);
    form->addRow(tr("Component"), m_component);
    form->addRow(m_requirements);

    connect(m_id, &QLineEdit::editingFinished, this, &TestsPage::rename);
    connect(m_title, &QLineEdit::textChanged, this, [this] { store(QStringLiteral("title")); });
    connect(m_procedure, &QPlainTextEdit::textChanged, this, [this] { store(QStringLiteral("procedure")); });
    connect(m_expected, &QPlainTextEdit::textChanged, this, [this] { store(QStringLiteral("expected")); });
    connect(m_method, &QComboBox::currentIndexChanged, this, [this] { store(); });
    connect(m_component, &QComboBox::activated, this, [this] {
        const QString id = m_current;
        store();
        refreshTable();
        if (m_table->currentId() != id)
            emit navigate(id);
    });
    connect(m_requirements, &LinkList::editRequested, this, &TestsPage::editRequirements);
    connect(m_requirements, &LinkList::navigate, this, &Page::navigate);
    return w;
}

void TestsPage::refreshTable()
{
    m_table->setTable(testsTable(m_project, m_scope));
}

void TestsPage::refresh()
{
    refreshTable();
    if (m_table->currentId().isEmpty() && m_table->model()->rowCount() > 0)
        m_table->selectRow(0);
    load();
}

void TestsPage::showItem(const QString &id)
{
    if (!m_table->selectId(id)) {
        m_search->clear();
        m_table->selectId(id);
    }
}

void TestsPage::load()
{
    const QScopedValueRollback<bool> guard(m_loading, true);
    m_current = m_table->currentId();
    const TestCase *t = m_project.test(m_current);
    m_editor->widget()->setEnabled(t);
    m_component->clear();
    for (const Component &c : std::as_const(m_project.components))
        m_component->addItem(QStringLiteral("%1  %2").arg(c.code, c.name), c.code);

    const TestCase empty;
    const TestCase &v = t ? *t : empty;
    m_id->setText(v.id);
    m_title->setText(v.title);
    m_component->selectKey(v.component);
    m_method->selectKey(v.method);
    m_procedure->setPlainText(v.procedure);
    m_expected->setPlainText(v.expected);
    QStringList result{labelOf(testStatuses(), v.status())};
    if (!v.runs.isEmpty()) {
        const TestRun &last = v.runs.last();
        result << (last.when.isEmpty() ? tr("date not recorded") : last.whenText());
        if (!last.tester.isEmpty())
            result << tr("performed by %1").arg(last.tester);
    }
    m_status->setText(result.join(QStringLiteral(", ")));
    m_requirements->setLinks(m_project, v.requirements);
    emit selectionChanged();
}

void TestsPage::store(const QString &field)
{
    TestCase *t = m_loading ? nullptr : m_project.test(m_current);
    if (!t)
        return;
    t->title = m_title->text();
    t->component = m_component->key();
    t->method = m_method->key();
    t->procedure = m_procedure->toPlainText();
    t->expected = m_expected->toPlainText();
    emit modified(field.isEmpty() ? QString() : m_current + u'/' + field);
    if (m_scope.isEmpty() || t->component == m_scope)
        refreshTable();
}

void TestsPage::rename()
{
    const QString to = m_id->text().trimmed();
    if (m_loading || m_current.isEmpty() || to == m_current)
        return;
    if (!m_project.renameTest(m_current, to)) {
        const QString message = Project::isValidIdentifier(to)
            ? tr("The identifier \"%1\" is already used in this project.").arg(to)
            : tr("\"%1\" is not a valid identifier. Use letters, digits, \".\", \"_\", \"/\" and \"-\".").arg(to);
        m_id->setText(m_current);
        QMessageBox::warning(this, tr("Identifier"), message);
        return;
    }
    m_current = to;
    refreshTable();
    m_table->selectId(to);
    load();
    emit modified();
}

void TestsPage::addNew()
{
    const QString component = m_scope.isEmpty() ? m_project.components.first().code : m_scope;
    const QString id = m_project.addTest(component);
    emit modified();
    refreshTable();
    showItem(id);
    m_title->setFocus();
}

void TestsPage::remove()
{
    const QString id = m_current;
    if (!m_project.test(id)
        || QMessageBox::question(this, tr("Delete test"), tr("Delete test %1?").arg(id)) != QMessageBox::Yes)
        return;
    m_project.removeTest(id);
    emit modified();
    refresh();
}

void TestsPage::editRequirements()
{
    const TestCase *t = m_project.test(m_current);
    if (!t)
        return;
    QStringList candidates;
    for (const Requirement *r : m_project.requirementsOf({}))
        candidates << r->id;
    LinkDialog dialog(tr("Requirements verified by %1").arg(t->id), m_project, candidates, t->requirements, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_project.test(m_current)->requirements = dialog.checkedIds();
    emit modified();
    refresh();
}

} // namespace rm
