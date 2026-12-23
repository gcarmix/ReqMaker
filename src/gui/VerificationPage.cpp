#include "VerificationPage.h"

#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

namespace rm {

namespace {
constexpr int kStatusColumn = 3; // in verificationTable()
const auto kTesterSetting = QStringLiteral("tester");
}

// ---- RunDialog

RunDialog::RunDialog(const TestCase &test, const TestRun &r, bool isNew, QWidget *parent) : QDialog(parent), m_initial(r)
{
    setWindowTitle(isNew ? tr("Record the result of %1").arg(test.id) : tr("Edit a result of %1").arg(test.id));
    m_result = new ComboBox;
    for (const Choice &c : testStatuses())
        if (c.key != QLatin1String("notrun"))
            m_result->addItem(c.label, c.key);
    m_result->selectKey(r.result);

    const QDateTime now = QDateTime::currentDateTime();
    m_shownTime = r.time().isValid() ? r.time().toLocalTime() : now;
    m_shownTime.setTime(QTime(m_shownTime.time().hour(), m_shownTime.time().minute()));
    m_when = new QDateTimeEdit(m_shownTime);
    m_when->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm"));
    m_when->setCalendarPopup(true);
    m_when->setMaximumDateTime(qMax(now, m_shownTime)); // results cannot come from the future
    m_tester = new QLineEdit(r.tester);
    m_witness = new QLineEdit(r.witness);
    m_witness->setPlaceholderText(tr("Optional, e.g. quality assurance or customer"));
    m_version = new QLineEdit(r.itemVersion);
    m_version->setToolTip(tr("Version, build or serial number of the item that was tested"));
    m_actual = makeTextEdit(5, tr("What was observed or measured; deviations and problems"));
    m_actual->setPlainText(r.actual);

    auto *form = new QFormLayout(this);
    auto *title = new QLabel(test.title);
    title->setWordWrap(true);
    form->addRow(tr("Test"), title);
    form->addRow(tr("Result"), m_result);
    form->addRow(tr("Date and time"), m_when);
    form->addRow(tr("Performed by"), m_tester);
    form->addRow(tr("Witnessed by"), m_witness);
    form->addRow(tr("Version tested"), m_version);
    form->addRow(tr("Actual result"), m_actual);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const auto validate = [this, buttons] {
        const bool named = !m_tester->text().trimmed().isEmpty();
        buttons->button(QDialogButtonBox::Ok)->setEnabled(named);
        m_tester->setPlaceholderText(tr("Required"));
    };
    connect(m_tester, &QLineEdit::textChanged, this, validate);
    validate();
    (r.tester.isEmpty() ? static_cast<QWidget *>(m_tester) : m_actual)->setFocus();
    resize(520, sizeHint().height());
}

TestRun RunDialog::run() const
{
    TestRun r = m_initial;
    r.result = m_result->key();
    if (!m_initial.time().isValid() || m_when->dateTime() != m_shownTime) // keep the original time zone if unchanged
        r.setTime(m_when->dateTime());
    r.tester = m_tester->text().trimmed();
    r.witness = m_witness->text().trimmed();
    r.itemVersion = m_version->text().trimmed();
    r.actual = m_actual->toPlainText().trimmed();
    return r;
}

// ---- VerificationPage

VerificationPage::VerificationPage(Project &project, QSettings &settings, QWidget *parent)
    : Page(project, parent), m_settings(settings)
{
    auto *search = new QLineEdit;
    search->setObjectName(QStringLiteral("search"));
    search->setPlaceholderText(tr("Search tests…"));
    search->setClearButtonEnabled(true);
    m_statusFilter = new ComboBox;
    m_statusFilter->addItem(tr("All results"), QString());
    for (const Choice &c : testStatuses())
        m_statusFilter->addItem(c.label, c.label);
    auto *bar = new QHBoxLayout;
    bar->addWidget(search, 2);
    bar->addWidget(m_statusFilter, 1);

    m_table = new ItemTable;
    auto *details = new QWidget;
    auto *form = new QVBoxLayout(details);
    m_heading = new QLabel;
    m_heading->setWordWrap(true);
    QFont bold = m_heading->font();
    bold.setBold(true);
    m_heading->setFont(bold);
    m_procedure = makeTextEdit(5);
    m_expected = makeTextEdit(3);
    m_procedure->setReadOnly(true);
    m_expected->setReadOnly(true);
    m_procedure->setMaximumHeight(m_procedure->minimumHeight()); // leave the room to the results
    m_expected->setMaximumHeight(m_expected->minimumHeight());
    m_runs = new QTableWidget(0, 6);
    m_runs->setHorizontalHeaderLabels(
        {tr("Date"), tr("Result"), tr("Performed by"), tr("Witnessed by"), tr("Version"), tr("Actual result")});
    m_runs->verticalHeader()->hide();
    m_runs->horizontalHeader()->setStretchLastSection(true);
    m_runs->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_runs->setSelectionMode(QAbstractItemView::SingleSelection);
    m_runs->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_runs->setTabKeyNavigation(false);
    m_runs->setMinimumHeight(170);
    m_requirements = new LinkList(tr("Verified requirements"), false);
    form->addWidget(m_heading);
    form->addWidget(new QLabel(tr("Procedure")));
    form->addWidget(m_procedure);
    form->addWidget(new QLabel(tr("Expected result")));
    form->addWidget(m_expected);
    form->addWidget(new QLabel(tr("Results, latest first")));
    form->addWidget(m_runs, 1);
    form->addWidget(m_requirements);
    m_details = new QScrollArea;
    m_details->setWidgetResizable(true);
    m_details->setFrameShape(QFrame::NoFrame);
    m_details->setWidget(details);

    auto *splitter = new QSplitter;
    splitter->addWidget(m_table);
    splitter->addWidget(m_details);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(bar);
    layout->addWidget(splitter, 1);

    connect(search, &QLineEdit::textChanged, m_table->filter(), &TableFilter::setSearch);
    connect(m_statusFilter, &QComboBox::currentIndexChanged, this,
            [this] { m_table->filter()->setExact(kStatusColumn, m_statusFilter->key()); });
    connect(m_table, &ItemTable::currentIdChanged, this, &VerificationPage::load);
    connect(m_runs, &QTableWidget::itemSelectionChanged, this, &Page::selectionChanged);
    connect(m_runs, &QTableWidget::cellDoubleClicked, this, &VerificationPage::editRecord);
    connect(m_requirements, &LinkList::navigate, this, &Page::navigate);
}

void VerificationPage::refresh()
{
    m_table->setTable(verificationTable(m_project, m_scope));
    if (m_table->currentId().isEmpty() && m_table->model()->rowCount() > 0)
        m_table->selectRow(0);
    load();
}

void VerificationPage::showItem(const QString &id)
{
    if (!m_table->selectId(id)) {
        findChild<QLineEdit *>(QStringLiteral("search"))->clear();
        m_statusFilter->setCurrentIndex(0);
        m_table->selectId(id);
    }
}

void VerificationPage::load()
{
    m_current = m_table->currentId();
    const TestCase *t = m_project.test(m_current);
    const TestCase empty;
    const TestCase &v = t ? *t : empty;
    m_details->widget()->setEnabled(t);
    m_heading->setText(t ? itemLabel(m_project, v.id) : tr("No test selected"));
    m_procedure->setPlainText(v.procedure);
    m_expected->setPlainText(v.expected);
    m_requirements->setLinks(m_project, v.requirements);
    m_runs->setRowCount(0);
    m_runs->setRowCount(v.runs.size());
    for (int row = 0; row < v.runs.size(); ++row) {
        const TestRun &r = v.runs[v.runs.size() - 1 - row];
        const QStringList cells{r.whenText(), labelOf(testStatuses(), r.result), r.tester, r.witness, r.itemVersion, r.actual};
        for (int c = 0; c < cells.size(); ++c) {
            auto *item = new QTableWidgetItem(cells[c].simplified());
            item->setToolTip(QStringLiteral("<qt>%1</qt>").arg(cells[c].toHtmlEscaped().replace(u'\n', QLatin1String("<br>"))));
            m_runs->setItem(row, c, item);
        }
    }
    if (!v.runs.isEmpty())
        m_runs->selectRow(0);
    m_runs->resizeColumnsToContents();
    emit selectionChanged();
}

int VerificationPage::currentRun() const
{
    const TestCase *t = m_project.test(m_current);
    const QList<QTableWidgetSelectionRange> rows = m_runs->selectedRanges();
    return t && !rows.isEmpty() ? t->runs.size() - 1 - rows.first().topRow() : -1;
}

bool VerificationPage::hasRecord() const
{
    return currentRun() >= 0;
}

void VerificationPage::record(const QString &result)
{
    const TestCase *t = m_project.test(m_current);
    if (!t)
        return;
    TestRun r;
    r.result = result;
    r.tester = m_settings.value(kTesterSetting).toString();
    r.itemVersion = t->runs.isEmpty() ? m_project.info.version : t->runs.last().itemVersion;
    RunDialog dialog(*t, r, true, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    r = dialog.run();
    m_settings.setValue(kTesterSetting, r.tester);
    m_project.test(m_current)->addRun(r);
    emit modified();
    refresh();
}

void VerificationPage::editRecord()
{
    const int index = currentRun();
    if (index < 0)
        return;
    const TestCase copy = *m_project.test(m_current);
    RunDialog dialog(copy, copy.runs[index], false, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    TestCase *t = m_project.test(m_current);
    t->runs.removeAt(index);
    t->addRun(dialog.run());
    emit modified();
    refresh();
}

void VerificationPage::deleteRecord()
{
    const int index = currentRun();
    if (index < 0)
        return;
    const TestRun r = m_project.test(m_current)->runs[index];
    if (QMessageBox::question(this, tr("Delete result"),
                              tr("Delete the result \"%1\" of %2 (%3)?")
                                  .arg(labelOf(testStatuses(), r.result), m_current, r.whenText()))
        != QMessageBox::Yes)
        return;
    m_project.test(m_current)->runs.removeAt(index);
    emit modified();
    refresh();
}

} // namespace rm
