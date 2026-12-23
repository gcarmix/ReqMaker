#include "Dialogs.h"
#include "core/ReportExport.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QVBoxLayout>

namespace rm {

namespace {

QDialogButtonBox *addButtons(QDialog *dialog, QFormLayout *form)
{
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    form->addRow(buttons);
    return buttons;
}

} // namespace

// ---- ProjectDialog

ProjectDialog::ProjectDialog(const ProjectInfo &i, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Project properties"));
    auto *form = new QFormLayout(this);
    const auto line = [&](const QString &label, const QString &value) {
        auto *edit = new QLineEdit(value);
        form->addRow(label, edit);
        return edit;
    };
    const auto text = [&](const QString &label, const QString &value) {
        auto *edit = makeTextEdit(2);
        edit->setPlainText(value);
        form->addRow(label, edit);
        return edit;
    };
    m_name = line(tr("Project name"), i.name);
    m_number = line(tr("Document number"), i.documentNumber);
    m_number->setPlaceholderText(tr("Base number, e.g. ACME-0042"));
    m_version = line(tr("Version"), i.version);
    m_date = line(tr("Date"), i.date);
    m_contract = line(tr("Contract number"), i.contractNumber);
    m_cdrl = line(tr("CDRL item number"), i.cdrlItem);
    m_preparedFor = text(tr("Prepared for"), i.preparedFor);
    m_preparedBy = text(tr("Prepared by"), i.preparedBy);
    m_classification = line(tr("Security marking"), i.classification);
    m_distribution = text(tr("Distribution statement"), i.distribution);
    addButtons(this, form);
    resize(560, sizeHint().height());
}

ProjectInfo ProjectDialog::info() const
{
    ProjectInfo i;
    i.name = m_name->text().trimmed();
    i.documentNumber = m_number->text().trimmed();
    i.version = m_version->text().trimmed();
    i.date = m_date->text().trimmed();
    i.contractNumber = m_contract->text().trimmed();
    i.cdrlItem = m_cdrl->text().trimmed();
    i.preparedFor = m_preparedFor->toPlainText().trimmed();
    i.preparedBy = m_preparedBy->toPlainText().trimmed();
    i.classification = m_classification->text().trimmed();
    i.distribution = m_distribution->toPlainText().trimmed();
    return i;
}

// ---- NewProjectDialog

NewProjectDialog::NewProjectDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("New project"));
    auto *form = new QFormLayout(this);
    m_name = new QLineEdit;
    m_system = new QLineEdit;
    m_code = new QLineEdit(QStringLiteral("SYS"));
    m_system->setPlaceholderText(tr("Same as the project"));
    m_code->setToolTip(tr("Prefix of the requirement identifiers, e.g. SYS-0001"));
    form->addRow(tr("Project name"), m_name);
    form->addRow(tr("System name"), m_system);
    form->addRow(tr("System code"), m_code);
    QPushButton *ok = addButtons(this, form)->button(QDialogButtonBox::Ok);
    const auto validate = [this, ok] {
        ok->setEnabled(!m_name->text().trimmed().isEmpty() && Project::isValidIdentifier(m_code->text()));
    };
    connect(m_name, &QLineEdit::textChanged, this, validate);
    connect(m_code, &QLineEdit::textChanged, this, validate);
    validate();
    resize(420, sizeHint().height());
}

Project NewProjectDialog::project() const
{
    const QString name = m_name->text().trimmed(), system = m_system->text().trimmed();
    return Project::createNew(name, m_code->text(), system.isEmpty() ? name : system);
}

// ---- ComponentDialog

ComponentDialog::ComponentDialog(const Project &p, const Component &c, const QString &originalCode, QWidget *parent)
    : QDialog(parent), m_initial(c)
{
    setWindowTitle(originalCode.isEmpty() ? tr("New component") : tr("Component %1").arg(originalCode));
    const bool isRoot = c.parent.isEmpty();
    const bool hasChildren = !originalCode.isEmpty() && !p.childComponents(originalCode).isEmpty();

    auto *form = new QFormLayout(this);
    m_code = new QLineEdit(c.code);
    m_code->setPlaceholderText(tr("Short prefix, e.g. NAV"));
    m_name = new QLineEdit(c.name);
    m_kind = new ComboBox;
    for (const Choice &k : componentKinds()) {
        Component probe;
        probe.kind = k.key;
        if ((k.key == QLatin1String("system")) != isRoot || (hasChildren && !probe.canHaveChildren()))
            continue;
        m_kind->addItem(k.label, k.key);
    }
    m_kind->selectKey(c.kind);
    m_description = makeTextEdit(4, tr("Purpose and general nature; used as the system overview of the specification"));
    m_description->setPlainText(c.description);
    auto *hint = new QLabel;
    hint->setWordWrap(true);
    form->addRow(tr("Code"), m_code);
    form->addRow(tr("Name"), m_name);
    form->addRow(tr("Kind"), m_kind);
    form->addRow(tr("Description"), m_description);
    form->addRow(hint);
    QPushButton *ok = addButtons(this, form)->button(QDialogButtonBox::Ok);

    const auto validate = [=, &p] {
        const QString code = m_code->text();
        QString problem;
        if (!Project::isValidIdentifier(code))
            problem = tr("The code may contain letters, digits, \".\", \"_\", \"/\" and \"-\".");
        else if (code.compare(originalCode, Qt::CaseInsensitive) != 0 && !p.isCodeFree(code))
            problem = tr("This code is already used.");
        else if (m_name->text().trimmed().isEmpty())
            problem = tr("Enter a name.");
        else if (!originalCode.isEmpty() && code != originalCode)
            problem = tr("Existing requirements keep their identifiers; new ones will use the new code.");
        hint->setText(problem);
        ok->setEnabled(Project::isValidIdentifier(code) && !m_name->text().trimmed().isEmpty()
                       && (code.compare(originalCode, Qt::CaseInsensitive) == 0 || p.isCodeFree(code)));
    };
    connect(m_code, &QLineEdit::textChanged, this, validate);
    connect(m_name, &QLineEdit::textChanged, this, validate);
    validate();
    resize(480, sizeHint().height());
}

Component ComponentDialog::component() const
{
    Component c = m_initial;
    c.code = m_code->text();
    c.name = m_name->text().trimmed();
    c.kind = m_kind->key();
    c.description = m_description->toPlainText().trimmed();
    return c;
}

// ---- ReportDialog

ReportDialog::ReportDialog(const Component &c, bool hasChildren, QWidget *parent)
    : QDialog(parent), m_subcomponents(new QCheckBox(tr("Include the tests of the components below it")))
{
    setWindowTitle(tr("Acceptance Test Report for %1").arg(c.code));
    auto *form = new QFormLayout(this);
    form->addRow(tr("Item"), new QLabel(QStringLiteral("%1  %2").arg(c.code, c.name)));
    m_subcomponents->setChecked(hasChildren);
    m_subcomponents->setEnabled(hasChildren);
    form->addRow(QString(), m_subcomponents);
    const auto text = [&](const QString &label, const QString &key, const QString &hint) {
        auto *edit = makeTextEdit(3, hint);
        edit->setPlainText(c.sections.value(key));
        form->addRow(label, edit);
        m_texts.append({key, edit});
    };
    text(tr("Overall assessment"), report::assessment, tr("Your judgement of the item; the figures are added automatically"));
    text(tr("Test environment"), report::environment, tr("Differences from the real environment and their effect on the results"));
    text(tr("Recommendations"), report::recommendations, tr("Recommended improvements"));
    text(tr("Notes"), report::notes, tr("Abbreviations and other information"));
    addButtons(this, form)->button(QDialogButtonBox::Ok)->setText(tr("Export…"));
    resize(600, sizeHint().height());
}

bool ReportDialog::includeSubcomponents() const
{
    return m_subcomponents->isChecked();
}

void ReportDialog::applyTo(Component &c) const
{
    for (const auto &[key, edit] : m_texts) {
        if (edit->toPlainText().trimmed().isEmpty())
            c.sections.remove(key);
        else
            c.sections[key] = edit->toPlainText().trimmed();
    }
}

// ---- LinkDialog

LinkDialog::LinkDialog(const QString &title, const Project &p, const QStringList &candidates, const QStringList &checked,
                       QWidget *parent)
    : QDialog(parent), m_list(new QListWidget)
{
    setWindowTitle(title);
    auto *search = new QLineEdit;
    search->setPlaceholderText(tr("Search…"));
    search->setClearButtonEnabled(true);
    for (const QString &id : candidates) {
        auto *item = new QListWidgetItem(itemLabel(p, id), m_list);
        item->setData(Qt::UserRole, id);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(checked.contains(id) ? Qt::Checked : Qt::Unchecked);
        if (const Requirement *r = p.requirement(id))
            item->setToolTip(QStringLiteral("<qt>%1</qt>").arg(r->text.toHtmlEscaped()));
    }
    connect(search, &QLineEdit::textChanged, this, [this](const QString &text) {
        for (int i = 0; i < m_list->count(); ++i)
            m_list->item(i)->setHidden(!m_list->item(i)->text().contains(text.trimmed(), Qt::CaseInsensitive));
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(search);
    layout->addWidget(m_list);
    if (candidates.isEmpty())
        layout->addWidget(new QLabel(tr("There is nothing to link to yet.")));
    layout->addWidget(buttons);
    resize(560, 480);
}

QStringList LinkDialog::checkedIds() const
{
    QStringList out;
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->checkState() == Qt::Checked)
            out << m_list->item(i)->data(Qt::UserRole).toString();
    return out;
}

} // namespace rm
