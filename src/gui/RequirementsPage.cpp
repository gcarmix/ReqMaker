#include "RequirementsPage.h"
#include "Dialogs.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSplitter>
#include <QVBoxLayout>

namespace rm {

namespace {
constexpr int kTypeColumn = 4; // in requirementsTable()
}

RequirementsPage::RequirementsPage(Project &project, QWidget *parent) : Page(project, parent)
{
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search requirements…"));
    m_search->setObjectName(QStringLiteral("search"));
    m_search->setClearButtonEnabled(true);
    m_typeFilter = new ComboBox;
    m_typeFilter->addItem(tr("All types"), QString());
    for (const Choice &t : requirementTypes())
        m_typeFilter->addItem(t.label, t.label);

    auto *bar = new QHBoxLayout;
    bar->addWidget(m_search, 2);
    bar->addWidget(m_typeFilter, 1);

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
    connect(m_typeFilter, &QComboBox::currentIndexChanged, this,
            [this] { m_table->filter()->setExact(kTypeColumn, m_typeFilter->key()); });
    connect(m_table, &ItemTable::currentIdChanged, this, &RequirementsPage::load);
}

QWidget *RequirementsPage::buildEditor()
{
    auto *w = new QWidget;
    auto *form = new QFormLayout(w);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_id = new QLineEdit;
    m_title = new QLineEdit;
    m_text = makeTextEdit(5, tr("The system shall…"));
    m_component = new ComboBox;
    m_type = new ComboBox(requirementTypes());
    m_group = new ComboBox;
    m_group->setEditable(true);
    m_group->setInsertPolicy(QComboBox::NoInsert);
    m_criticality = new ComboBox(criticalities());
    m_status = new ComboBox(requirementStatuses());
    m_rationale = makeTextEdit(3);
    m_source = new QLineEdit;
    m_source->setPlaceholderText(tr("Origin, e.g. customer document or meeting"));

    auto *methods = new QWidget;
    auto *methodLayout = new QVBoxLayout(methods);
    methodLayout->setContentsMargins(0, 0, 0, 0);
    methodLayout->setSpacing(2);
    for (const Choice &m : verificationMethods()) {
        auto *box = new QCheckBox(m.label);
        box->setProperty("key", m.key);
        methodLayout->addWidget(box);
        m_methods << box;
        connect(box, &QCheckBox::toggled, this, [this] { store(); });
    }

    form->addRow(tr("Identifier"), m_id);
    form->addRow(tr("Title"), m_title);
    form->addRow(tr("Requirement"), m_text);
    form->addRow(tr("Type"), m_type);
    form->addRow(tr("Group"), m_group);
    form->addRow(tr("Verification"), methods);
    form->addRow(tr("Criticality"), m_criticality);
    form->addRow(tr("Status"), m_status);
    form->addRow(tr("Component"), m_component);
    m_verification = new QLabel;
    m_verification->setToolTip(tr("Verified when the latest result of every linked test is \"Passed\""));
    form->addRow(tr("Verified"), m_verification);
    form->addRow(tr("Rationale"), m_rationale);
    form->addRow(tr("Source"), m_source);

    m_parents = new LinkList(tr("Traces to"), true);
    m_derived = new LinkList(tr("Derived requirements"), false);
    m_tests = new LinkList(tr("Verified by tests"), true);
    for (LinkList *list : {m_parents, m_derived, m_tests}) {
        form->addRow(list);
        connect(list, &LinkList::navigate, this, &Page::navigate);
    }
    m_tests->addButton(tr("Add test"), tr("Create a test that verifies this requirement"));
    connect(m_tests, &LinkList::addRequested, this, &RequirementsPage::addTest);
    connect(m_parents, &LinkList::editRequested, this, &RequirementsPage::editParents);
    connect(m_tests, &LinkList::editRequested, this, &RequirementsPage::editTests);

    connect(m_id, &QLineEdit::editingFinished, this, &RequirementsPage::rename);
    connect(m_title, &QLineEdit::textChanged, this, [this] { store(QStringLiteral("title")); });
    connect(m_source, &QLineEdit::textChanged, this, [this] { store(QStringLiteral("source")); });
    connect(m_text, &QPlainTextEdit::textChanged, this, [this] { store(QStringLiteral("text")); });
    connect(m_rationale, &QPlainTextEdit::textChanged, this, [this] { store(QStringLiteral("rationale")); });
    connect(m_group, &QComboBox::currentTextChanged, this, [this] { store(QStringLiteral("group")); });
    for (ComboBox *box : {m_criticality, m_status})
        connect(box, &QComboBox::currentIndexChanged, this, [this] { store(); });
    connect(m_type, &QComboBox::currentIndexChanged, this, [this] {
        if (m_loading)
            return;
        store();
        updateGroupField();
    });
    connect(m_component, &QComboBox::activated, this, [this] {
        const QString id = m_current;
        store();
        refreshTable();
        if (m_table->currentId() != id) // it moved out of the displayed component
            emit navigate(id);
    });
    return w;
}

void RequirementsPage::refreshTable()
{
    m_table->setTable(requirementsTable(m_project, m_scope));
}

void RequirementsPage::refresh()
{
    refreshTable();
    if (m_table->currentId().isEmpty() && m_table->model()->rowCount() > 0)
        m_table->selectRow(0);
    load();
}

void RequirementsPage::showItem(const QString &id)
{
    if (!m_table->selectId(id)) {
        m_search->clear();
        m_typeFilter->setCurrentIndex(0);
        m_table->selectId(id);
    }
}

void RequirementsPage::load()
{
    const QScopedValueRollback<bool> guard(m_loading, true);
    m_current = m_table->currentId();
    const Requirement *r = m_project.requirement(m_current);
    m_editor->widget()->setEnabled(r);

    m_component->clear();
    for (const Component &c : std::as_const(m_project.components))
        m_component->addItem(QStringLiteral("%1  %2").arg(c.code, c.name), c.code);

    const Requirement empty;
    const Requirement &v = r ? *r : empty;
    m_id->setText(v.id);
    m_title->setText(v.title);
    m_text->setPlainText(v.text);
    m_component->selectKey(v.component);
    m_type->selectKey(v.type);
    m_criticality->selectKey(v.criticality);
    m_status->selectKey(v.status);
    m_rationale->setPlainText(v.rationale);
    m_source->setText(v.source);
    for (QCheckBox *box : std::as_const(m_methods))
        box->setChecked(v.verification.contains(box->property("key").toString()));
    m_verification->setText(r ? verificationIndex(m_project).value(v.id).text() : QString());
    updateGroupField();
    m_parents->setLinks(m_project, v.parents);
    m_derived->setLinks(m_project, m_project.derivedIndex().value(v.id));
    m_tests->setLinks(m_project, m_project.testIndex().value(v.id));
    emit selectionChanged();
}

void RequirementsPage::updateGroupField()
{
    const QScopedValueRollback<bool> guard(m_loading, true);
    const Requirement *r = m_project.requirement(m_current);
    const bool grouped = r && typeIsGrouped(r->type);
    m_group->clear();
    m_group->setEnabled(grouped);
    m_group->lineEdit()->setPlaceholderText(grouped ? tr("Capability or interface name") : tr("Not used by this type"));
    if (!grouped)
        return;
    QStringList names;
    for (const Requirement &other : std::as_const(m_project.requirements))
        if (other.component == r->component && other.type == r->type && !other.group.isEmpty())
            names << other.group;
    names.removeDuplicates();
    m_group->addItems(names);
    m_group->setCurrentText(r->group);
}

void RequirementsPage::store(const QString &field)
{
    Requirement *r = m_loading ? nullptr : m_project.requirement(m_current);
    if (!r)
        return;
    r->title = m_title->text();
    r->text = m_text->toPlainText();
    r->component = m_component->key();
    r->type = m_type->key();
    if (typeIsGrouped(r->type) && m_group->isEnabled())
        r->group = m_group->currentText();
    r->criticality = m_criticality->key();
    r->status = m_status->key();
    r->rationale = m_rationale->toPlainText();
    r->source = m_source->text();
    r->verification.clear();
    for (const QCheckBox *box : std::as_const(m_methods))
        if (box->isChecked())
            r->verification << box->property("key").toString();
    emit modified(field.isEmpty() ? QString() : m_current + u'/' + field);
    if (m_scope.isEmpty() || r->component == m_scope)
        refreshTable();
}

void RequirementsPage::rename()
{
    const QString to = m_id->text().trimmed();
    if (m_loading || m_current.isEmpty() || to == m_current)
        return;
    if (!m_project.renameRequirement(m_current, to)) {
        const QString message = Project::isValidIdentifier(to)
            ? tr("The identifier \"%1\" is already used in this project.").arg(to)
            : tr("\"%1\" is not a valid identifier. Use letters, digits, \".\", \"_\", \"/\" and \"-\".").arg(to);
        m_id->setText(m_current); // first, as the message box takes the focus and would trigger this again
        QMessageBox::warning(this, tr("Identifier"), message);
        return;
    }
    m_current = to;
    refreshTable();
    m_table->selectId(to);
    load();
    emit modified();
}

void RequirementsPage::addNew()
{
    const QString component = m_scope.isEmpty() ? m_project.components.first().code : m_scope;
    const QString id = m_project.addRequirement(component);
    emit modified();
    refreshTable();
    showItem(id);
    m_title->setFocus();
}

void RequirementsPage::duplicate()
{
    const QString id = m_project.duplicateRequirement(m_current);
    if (id.isEmpty())
        return;
    emit modified();
    refreshTable();
    showItem(id);
}

void RequirementsPage::remove()
{
    const QString id = m_current;
    if (!m_project.requirement(id))
        return;
    const int links = m_project.derivedIndex().value(id).size() + m_project.testIndex().value(id).size();
    QString question = tr("Delete requirement %1?").arg(id);
    if (links > 0)
        question += u'\n' + tr("%n link(s) from derived requirements and tests will be removed too.", nullptr, links);
    if (QMessageBox::question(this, tr("Delete requirement"), question) != QMessageBox::Yes)
        return;
    m_project.removeRequirement(id);
    emit modified();
    refresh();
}

void RequirementsPage::editParents()
{
    const Requirement *r = m_project.requirement(m_current);
    if (!r)
        return;
    const QStringList excluded = QStringList{r->id} + m_project.derivedClosure(r->id);
    QStringList candidates;
    for (const Requirement *other : m_project.requirementsOf({}))
        if (!excluded.contains(other->id))
            candidates << other->id;
    LinkDialog dialog(tr("%1 traces to").arg(r->id), m_project, candidates, r->parents, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_project.requirement(m_current)->parents = dialog.checkedIds();
    emit modified();
    refresh();
}

void RequirementsPage::addTest()
{
    commit();
    const Requirement *r = m_project.requirement(m_current);
    if (!r)
        return;
    const QString id = m_project.addTest(r->component);
    TestCase *t = m_project.test(id);
    t->requirements << r->id;
    if (!r->verification.isEmpty() && !r->verification.contains(t->method))
        t->method = r->verification.first(); // e.g. a requirement verified by analysis
    emit modified();
    emit testAdded(id);
}

void RequirementsPage::editTests()
{
    const QString id = m_current;
    QStringList candidates;
    for (const TestCase *t : m_project.testsOf({}))
        candidates << t->id;
    LinkDialog dialog(tr("Tests that verify %1").arg(id), m_project, candidates, m_project.testIndex().value(id), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const QStringList chosen = dialog.checkedIds();
    for (TestCase &t : m_project.tests) {
        const bool linked = t.requirements.contains(id), wanted = chosen.contains(t.id);
        if (wanted && !linked)
            t.requirements << id;
        else if (!wanted && linked)
            t.requirements.removeAll(id);
    }
    emit modified();
    refresh();
}

} // namespace rm
