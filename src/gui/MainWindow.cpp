#include "MainWindow.h"
#include "Dialogs.h"
#include "DocumentPage.h"
#include "RequirementsPage.h"
#include "Ribbon.h"
#include "StructurePage.h"
#include "TestsPage.h"
#include "Theme.h"
#include "TracePage.h"
#include "VerificationPage.h"
#include "core/ReportExport.h"
#include "core/SpecExport.h"
#include "core/XlsxExport.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QStatusBar>
#include <QButtonGroup>
#include <QKeyEvent>
#include <QLabel>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <functional>

namespace rm {

namespace {

// Portable: settings live beside the executable, falling back to the user profile on read-only media.
// A macOS application bundle is signed and must not change, so there they are always in the user profile.
QString settingsPath()
{
    const QString file = QApplication::applicationName().toLower() + QStringLiteral(".ini"); // the tests have their own
    const QString appDir = QApplication::applicationDirPath();
    if (!appDir.endsWith(QStringLiteral(".app/Contents/MacOS")) && QFileInfo(appDir).isWritable())
        return QDir(appDir).filePath(file);
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)).filePath(file);
}

const auto kSuffix = QStringLiteral("rmp");
constexpr int kMaxRecent = 8;
constexpr int kMaxUndo = 200;
constexpr int kMergeWindowMs = 2000; // a longer pause in typing starts a new undo step

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_settings(std::make_unique<QSettings>(settingsPath(), QSettings::IniFormat))
{
    m_tree = new QTreeWidget;
    m_tree->setObjectName(QStringLiteral("structureTree"));
    m_tree->setHeaderHidden(true);
    m_tree->setContextMenuPolicy(Qt::ActionsContextMenu);
    m_tree->setExpandsOnDoubleClick(false);

    m_structure = new StructurePage(m_project);
    m_requirements = new RequirementsPage(m_project);
    m_tests = new TestsPage(m_project);
    m_verification = new VerificationPage(m_project, *m_settings);
    m_trace = new TracePage(m_project);
    m_document = new DocumentPage(m_project);
    m_checks = new ChecksPage(m_project);
    m_pages = new QStackedWidget;
    for (Page *page : std::initializer_list<Page *>{m_structure, m_requirements, m_tests, m_verification, m_trace, m_document, m_checks}) {
        m_pages->addWidget(page);
        connect(page, &Page::modified, this, &MainWindow::setModified);
        connect(page, &Page::navigate, this, &MainWindow::navigate);
        connect(page, &Page::selectionChanged, this, &MainWindow::updateActions);
    }

    m_splitter = new QSplitter;
    m_splitter->addWidget(m_tree);
    m_splitter->addWidget(m_pages);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setSizes({230, 960});
    auto *central = new QWidget;
    auto *layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(buildNavigation());
    layout->addWidget(m_splitter, 1);
    setCentralWidget(central);
    buildCommands();
    buildStatusBar();

    connect(m_tree, &QTreeWidget::currentItemChanged, this, &MainWindow::scopeChanged);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, &MainWindow::editComponent);
    connect(m_structure->view(), &StructureView::selected, this, &MainWindow::selectComponent);
    connect(m_structure->view(), &StructureView::activated, this, &MainWindow::editComponent);
    connect(m_requirements, &RequirementsPage::testAdded, this, [this](const QString &id) {
        navigate(id);
        m_tests->editTitle();
    });
    connect(m_document, &DocumentPage::exportRequested, this, &MainWindow::exportSpecification);

    resize(1280, 800);
    restoreGeometry(m_settings->value(QStringLiteral("geometry")).toByteArray());
    m_splitter->restoreState(m_settings->value(QStringLiteral("splitter")).toByteArray());
    updateRecentMenu();
    setProject(Project::createNew(tr("New project"), QStringLiteral("SYS"), tr("System")), {});
    showPage(m_structure);
    statusBar()->showMessage(tr("Create or open a project, then add requirements."));
}

MainWindow::~MainWindow() = default;

QWidget *MainWindow::buildNavigation()
{
    auto *bar = new QWidget;
    bar->setObjectName(QStringLiteral("navigation"));
    bar->setAttribute(Qt::WA_StyledBackground);
    auto *layout = new QVBoxLayout(bar);
    layout->setContentsMargins(4, 6, 4, 6);
    layout->setSpacing(4);
    m_navigation = new QButtonGroup(this);
    const struct { Page *page; QString text; Glyph icon; } entries[] = {
        {m_structure, tr("Structure"), Glyph::Structure},     {m_requirements, tr("Requirements"), Glyph::Requirement},
        {m_tests, tr("Tests"), Glyph::Test},                  {m_verification, tr("Verification"), Glyph::Verify},
        {m_trace, tr("Traceability"), Glyph::Matrix},
        {m_document, tr("Specification"), Glyph::Specification}, {m_checks, tr("Checks"), Glyph::Checks},
    };
    for (const auto &e : entries) {
        auto *b = new QToolButton;
        b->setObjectName(QStringLiteral("navButton"));
        b->setText(e.text);
        b->setIcon(glyph(e.icon, true));
        b->setIconSize({30, 30});
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::StrongFocus);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setMinimumSize(92, 62);
        layout->addWidget(b);
        m_navigation->addButton(b);
        connect(b, &QToolButton::clicked, this, [this, page = e.page] { showPage(page); });
    }
    layout->addStretch(1);
    return bar;
}

void MainWindow::buildCommands()
{
    const auto action = [this](Glyph icon, const QString &text, const QKeySequence &key, auto slot) {
        auto *a = new QAction(glyph(icon), text, this);
        a->setShortcut(key);
        if (!key.isEmpty())
            a->setToolTip(QStringLiteral("%1 (%2)").arg(QString(text).remove(u'&'), key.toString(QKeySequence::NativeText)));
        addAction(a); // keeps the shortcut working while its button is not visible
        connect(a, &QAction::triggered, this, slot);
        return a;
    };
    const auto statusActions = [&](const Choices &choices, const QList<Glyph> &icons, auto *page) {
        QList<QAction *> out;
        for (int i = 0; i < choices.size(); ++i) {
            QAction *a = action(icons[i], choices[i].label, {}, [this, page, key = choices[i].key] {
                page->setStatus(key);
                updateActions(); // also when the status was already set
            });
            a->setCheckable(true);
            a->setData(choices[i].key);
            out << a;
        }
        return out;
    };

    // File menu
    auto *file = new QMenu(this);
    QAction *save = action(Glyph::Save, tr("&Save"), QKeySequence::Save, [this] { this->save(); });
    file->addAction(action(Glyph::NewFile, tr("&New project…"), QKeySequence::New, [this] { newProject(); }));
    file->addAction(action(Glyph::Open, tr("&Open…"), QKeySequence::Open, [this] { open(); }));
    m_recentMenu = file->addMenu(tr("Open &recent"));
    file->addSeparator();
    file->addAction(save);
    file->addAction(action(Glyph::Save, tr("Save &as…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), [this] { saveAs(); }));
    file->addSeparator();
    QAction *excel = action(Glyph::Excel, tr("Export to &Excel…"), QKeySequence(Qt::CTRL | Qt::Key_E), [this] { exportExcel(); });
    QAction *word = action(Glyph::Word, tr("Export SSS/SRS to &Word…"), QKeySequence(Qt::CTRL | Qt::Key_D),
                           [this] { exportSpecification(); });
    QAction *atr = action(Glyph::Report, tr("Export test &report (ATR)…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_D),
                          [this] { exportReport(); });
    file->addActions({excel, word, atr});
    file->addSeparator();
    file->addAction(action(Glyph::Info, tr("A&bout ReqMaker"), {}, [this] {
        QMessageBox::about(this, tr("About ReqMaker"),
                           tr("<h3>ReqMaker %1</h3><p>Requirements management for system engineers, following "
                              "MIL-STD-498.</p><p>Copyright © 2026 Carmix.</p>"
                              "<p>Free software under the "
                              "<a href=\"https://www.gnu.org/licenses/gpl-3.0.html\">GNU General Public License, "
                              "version 3</a>. It comes without any warranty.</p>"
                              "<p>Uses Qt %2 under the GNU Lesser General Public License, version 3.</p>")
                               .arg(QApplication::applicationVersion(), QLatin1String(qVersion())));
    }));
    file->addAction(tr("About Q&t"), this, [] { QApplication::aboutQt(); });
    file->addSeparator();
    file->addAction(action(Glyph::Quit, tr("&Quit"), QKeySequence::Quit, [this] { close(); }));

    m_undo = action(Glyph::Undo, tr("Undo"), QKeySequence::Undo, [this] { undo(); });
    m_redo = action(Glyph::Redo, tr("Redo"), QKeySequence::Redo, [this] { redo(); });
    m_redo->setShortcuts({QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), QKeySequence(Qt::CTRL | Qt::Key_Y)});
    qApp->installEventFilter(this);
    m_ribbon = new Ribbon(file, {save, m_undo, m_redo});
    setMenuWidget(m_ribbon);

    // Project
    m_projectTab = m_ribbon->addTab(tr("Project"));
    m_addComponent = action(Glyph::ComponentAdd, tr("Add component"), {}, [this] { addComponent(); });
    m_addComponent->setToolTip(tr("Add a subsystem, HWCI or CSCI below the selected component"));
    m_editComponent = action(Glyph::ComponentEdit, tr("Edit"), {}, [this] { editComponent(); });
    m_removeComponent = action(Glyph::ComponentDelete, tr("Delete"), {}, [this] { removeComponent(); });
    m_ribbon->addLarge(m_projectTab, {m_addComponent, m_editComponent, m_removeComponent});
    m_ribbon->addSeparator(m_projectTab);
    m_ribbon->addLarge(m_projectTab, {action(Glyph::Info, tr("Properties"), {}, [this] { editProject(); })});
    m_tree->addActions({m_addComponent, m_editComponent, m_removeComponent});
    m_structure->view()->addActions({m_addComponent, m_editComponent, m_removeComponent});

    // Requirement
    m_requirementTab = m_ribbon->addTab(tr("Requirement"));
    QAction *newReq = action(Glyph::RequirementAdd, tr("New requirement"), QKeySequence(Qt::CTRL | Qt::Key_R), [this] {
        showPage(m_requirements);
        m_requirements->addNew();
    });
    QAction *duplicate = action(Glyph::Duplicate, tr("Duplicate"), {}, [this] { m_requirements->duplicate(); });
    QAction *removeReq = action(Glyph::Delete, tr("Delete"), {}, [this] { m_requirements->remove(); });
    QAction *trace = action(Glyph::TraceUp, tr("Trace to…"), {}, [this] { m_requirements->editParents(); });
    trace->setToolTip(tr("Choose the higher-level requirements this one traces to"));
    QAction *linkTests = action(Glyph::LinkTest, tr("Link tests…"), {}, [this] { m_requirements->editTests(); });
    linkTests->setToolTip(tr("Choose the tests that verify this requirement"));
    QAction *addTest = action(Glyph::TestAdd, tr("Add test"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T),
                              [this] { m_requirements->addTest(); });
    addTest->setToolTip(tr("Create a test that verifies this requirement (%1)")
                            .arg(addTest->shortcut().toString(QKeySequence::NativeText)));
    m_requirementStatusActions = statusActions(requirementStatuses(), {Glyph::Draft, Glyph::Reviewed, Glyph::Approved}, m_requirements);
    m_requirementActions = QList<QAction *>{duplicate, removeReq, trace, addTest, linkTests} + m_requirementStatusActions;
    m_ribbon->addLarge(m_requirementTab, {newReq});
    m_ribbon->addSmall(m_requirementTab, {duplicate, removeReq});
    m_ribbon->addSeparator(m_requirementTab);
    m_ribbon->addLarge(m_requirementTab, {trace, addTest, linkTests});
    m_ribbon->addSeparator(m_requirementTab);
    m_ribbon->addLarge(m_requirementTab, m_requirementStatusActions);

    // Test
    m_testTab = m_ribbon->addTab(tr("Test"));
    QAction *newTest = action(Glyph::TestAdd, tr("New test"), QKeySequence(Qt::CTRL | Qt::Key_T), [this] {
        showPage(m_tests);
        m_tests->addNew();
    });
    QAction *removeTest = action(Glyph::Delete, tr("Delete"), {}, [this] { m_tests->remove(); });
    QAction *linkReqs = action(Glyph::LinkTest, tr("Link requirements…"), {}, [this] { m_tests->editRequirements(); });
    QAction *record = action(Glyph::Verify, tr("Record result…"), {}, [this] {
        const QString id = m_tests->currentId();
        showPage(m_verification);
        m_verification->showItem(id);
    });
    record->setToolTip(tr("Open this test on the Verification page"));
    m_testActions = {removeTest, linkReqs, record};
    m_ribbon->addLarge(m_testTab, {newTest, removeTest});
    m_ribbon->addSeparator(m_testTab);
    m_ribbon->addLarge(m_testTab, {linkReqs});
    m_ribbon->addSeparator(m_testTab);
    m_ribbon->addLarge(m_testTab, {record});

    // Verification
    m_verificationTab = m_ribbon->addTab(tr("Verification"));
    const struct { Glyph icon; QString key; } results[] = {
        {Glyph::Passed, QStringLiteral("passed")}, {Glyph::Failed, QStringLiteral("failed")}, {Glyph::Blocked, QStringLiteral("blocked")}};
    for (const auto &r : results) {
        QAction *a = action(r.icon, labelOf(testStatuses(), r.key), {}, [this, key = r.key] { m_verification->record(key); });
        a->setToolTip(tr("Record a new result with date and name"));
        m_resultActions << a;
    }
    m_editRecord = action(Glyph::RecordEdit, tr("Edit result…"), {}, [this] { m_verification->editRecord(); });
    m_deleteRecord = action(Glyph::RecordDelete, tr("Delete result"), {}, [this] { m_verification->deleteRecord(); });
    m_ribbon->addLarge(m_verificationTab, m_resultActions);
    m_ribbon->addSeparator(m_verificationTab);
    m_ribbon->addSmall(m_verificationTab, {m_editRecord, m_deleteRecord});
    m_ribbon->addSeparator(m_verificationTab);
    atr->setIconText(tr("Test report (ATR)"));
    m_ribbon->addLarge(m_verificationTab, {atr});

    // Export
    m_exportTab = m_ribbon->addTab(tr("Export"));
    excel->setIconText(tr("Excel"));
    word->setIconText(tr("SSS/SRS"));
    m_ribbon->addLarge(m_exportTab, {excel, word, atr});
}

void MainWindow::buildStatusBar()
{
    m_summary = new QLabel;
    m_fileLabel = new QLabel;
    m_zoomLabel = new QLabel;
    m_zoom = new QSlider(Qt::Horizontal);
    m_zoom->setRange(50, 200);
    m_zoom->setPageStep(10);
    m_zoom->setFixedWidth(140);
    m_zoom->setAccessibleName(tr("Zoom"));
    for (QWidget *w : std::initializer_list<QWidget *>{m_summary, m_fileLabel, m_zoomLabel, m_zoom})
        statusBar()->addPermanentWidget(w);
    connect(m_zoom, &QSlider::valueChanged, this, [this](int percent) {
        m_structure->view()->setZoom(percent);
        m_zoomLabel->setText(QStringLiteral("%1%").arg(percent));
    });
    connect(m_structure->view(), &StructureView::zoomRequested, m_zoom, &QSlider::setValue);
    m_zoom->setValue(100);
}

Page *MainWindow::currentPage() const
{
    return static_cast<Page *>(m_pages->currentWidget());
}

void MainWindow::showPage(Page *page)
{
    currentPage()->commit(); // before the refresh below reloads the editor
    m_pages->setCurrentWidget(page);
    m_navigation->buttons().at(m_pages->indexOf(page))->setChecked(true);
    m_tree->setVisible(page != m_structure); // the diagram shows the same hierarchy
    m_zoom->setVisible(page == m_structure);
    m_zoomLabel->setVisible(page == m_structure);
    if (page == m_structure)
        m_ribbon->setCurrentTab(m_projectTab);
    else if (page == m_requirements)
        m_ribbon->setCurrentTab(m_requirementTab);
    else if (page == m_tests)
        m_ribbon->setCurrentTab(m_testTab);
    else if (page == m_verification)
        m_ribbon->setCurrentTab(m_verificationTab);
    else if (page == m_document)
        m_ribbon->setCurrentTab(m_exportTab);
    refreshPage();
}

void MainWindow::updateActions()
{
    const Requirement *r = currentPage() == m_requirements ? m_project.requirement(m_requirements->currentId()) : nullptr;
    const TestCase *t = currentPage() == m_tests ? m_project.test(m_tests->currentId()) : nullptr;
    m_undo->setEnabled(!m_undoStack.isEmpty());
    m_redo->setEnabled(!m_redoStack.isEmpty());
    for (QAction *a : std::as_const(m_requirementActions))
        a->setEnabled(r);
    for (QAction *a : std::as_const(m_testActions))
        a->setEnabled(t);
    for (QAction *a : std::as_const(m_requirementStatusActions))
        a->setChecked(r && r->status == a->data().toString());
    const bool onVerification = currentPage() == m_verification;
    for (QAction *a : std::as_const(m_resultActions))
        a->setEnabled(onVerification && !m_verification->currentId().isEmpty());
    m_editRecord->setEnabled(onVerification && m_verification->hasRecord());
    m_deleteRecord->setEnabled(onVerification && m_verification->hasRecord());
}

void MainWindow::updateStatus()
{
    const VerificationSummary s = verificationSummary(m_project);
    m_summary->setText(tr("%1 components · %2 requirements · %3 tests · %4% verified")
                           .arg(m_project.components.size()).arg(s.requirements).arg(m_project.tests.size())
                           .arg(s.requirements ? 100 * s.verified / s.requirements : 0));
    m_fileLabel->setText(isWindowModified() ? tr("Unsaved changes") : m_path.isEmpty() ? tr("Not saved yet") : tr("Saved"));
}

// ---- Project life cycle

void MainWindow::setProject(const Project &p, const QString &path)
{
    m_project = p;
    m_path = path;
    m_undoStack.clear();
    m_redoStack.clear();
    m_mergeKey.clear();
    m_savedRevision = ++m_lastRevision;
    m_current = {m_project, m_lastRevision};
    setWindowModified(false);
    statusBar()->clearMessage();
    rebuildTree({});
    updateTitle();
}

void MainWindow::setModified(const QString &mergeKey)
{
    if (mergeKey.isEmpty() && m_project.toJson() == m_current.project.toJson())
        return; // e.g. a dialog accepted without changes
    const bool merge = !mergeKey.isEmpty() && mergeKey == m_mergeKey && m_sinceEdit.elapsed() < kMergeWindowMs;
    if (!merge) {
        m_undoStack << m_current;
        if (m_undoStack.size() > kMaxUndo)
            m_undoStack.removeFirst();
    }
    m_redoStack.clear();
    m_mergeKey = mergeKey;
    m_sinceEdit.start();
    m_current = {m_project, ++m_lastRevision};
    setWindowModified(true);
    updateActions();
    updateStatus();
}

void MainWindow::setNeverSaved()
{
    m_savedRevision = -1;
    setWindowModified(true);
    updateStatus();
}

void MainWindow::undo()
{
    currentPage()->commit();
    restore(m_undoStack, m_redoStack);
}

void MainWindow::redo()
{
    currentPage()->commit();
    restore(m_redoStack, m_undoStack);
}

void MainWindow::restore(QList<Snapshot> &from, QList<Snapshot> &to)
{
    if (from.isEmpty())
        return;
    const Snapshot before = m_current;
    to << before;
    m_current = from.takeLast();
    m_current.project.keepCountersOf(before.project);
    m_project = m_current.project;
    m_mergeKey.clear();
    setWindowModified(m_current.revision != m_savedRevision);
    updateTitle();
    rebuildTree(currentComponent());
    // Bring the affected item into view, unless the change was about components or their documents.
    const auto components = QStringLiteral("components");
    if (m_project.toJson()[components] == before.project.toJson()[components])
        navigate(m_project.firstDifference(before.project));
}

bool MainWindow::eventFilter(QObject *object, QEvent *event)
{
    // Text fields would otherwise claim Ctrl+Z for their own history, which is lost when the selection
    // changes. Search fields keep it, as they are not part of the project.
    if (event->type() == QEvent::ShortcutOverride && object->objectName() != QLatin1String("search")) {
        const auto *widget = qobject_cast<QWidget *>(object);
        const QKeySequence keys(static_cast<QKeyEvent *>(event)->keyCombination());
        if (widget && widget->window() == this && (m_undo->shortcuts().contains(keys) || m_redo->shortcuts().contains(keys))) {
            event->ignore();
            return true;
        }
    }
    return QMainWindow::eventFilter(object, event);
}

void MainWindow::updateTitle()
{
    const QString file = m_path.isEmpty() ? tr("unsaved") : QFileInfo(m_path).fileName();
    setWindowTitle(QStringLiteral("%1 (%2)[*] – ReqMaker").arg(m_project.info.name, file));
}

bool MainWindow::confirmDiscard()
{
    currentPage()->commit();
    if (!isWindowModified())
        return true;
    const auto answer = QMessageBox::question(this, tr("Unsaved changes"),
                                              tr("Save the changes to \"%1\"?").arg(m_project.info.name),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!confirmDiscard()) {
        event->ignore();
        return;
    }
    m_settings->setValue(QStringLiteral("geometry"), saveGeometry());
    m_settings->setValue(QStringLiteral("splitter"), m_splitter->saveState());
    event->accept();
}

void MainWindow::newProject()
{
    if (!confirmDiscard())
        return;
    NewProjectDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    setProject(dialog.project(), {});
    setNeverSaved();
}

void MainWindow::open()
{
    if (!confirmDiscard())
        return;
    const QString path = QFileDialog::getOpenFileName(this, tr("Open project"), QFileInfo(m_path).path(),
                                                      tr("ReqMaker projects (*.rmp);;Older ReqMaker projects (*.json);;All files (*)"));
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::openRequested(const QString &path)
{
    if (QApplication::activeModalWidget()) { // an open dialog refers to the current project
        QApplication::alert(this);
        return;
    }
    if (isMinimized())
        showNormal();
    raise();
    activateWindow();
    if (confirmDiscard())
        openFile(path);
}

bool MainWindow::openFile(const QString &path)
{
    Project p;
    QString error;
    QStringList warnings;
    if (!Project::load(path, p, error, warnings)) {
        QMessageBox::critical(this, tr("Open project"), tr("Cannot open %1.\n%2").arg(QDir::toNativeSeparators(path), error));
        return false;
    }
    setProject(p, QFileInfo(path).absoluteFilePath());
    addRecent(m_path);
    if (!warnings.isEmpty()) {
        setNeverSaved(); // the data in memory no longer matches the file
        QMessageBox box(QMessageBox::Warning, tr("Open project"),
                        tr("The file contained %n problem(s) that were corrected.", nullptr, warnings.size()),
                        QMessageBox::Ok, this);
        box.setDetailedText(warnings.join(u'\n'));
        box.exec();
    }
    return true;
}

bool MainWindow::save()
{
    currentPage()->commit();
    // Projects opened from an older .json file continue as .rmp.
    return QFileInfo(m_path).suffix().compare(kSuffix, Qt::CaseInsensitive) == 0 ? saveTo(m_path) : saveAs();
}

bool MainWindow::saveAs()
{
    currentPage()->commit();
    const QString path = askExportPath(tr("Save project"), m_project.info.name,
                                       tr("ReqMaker projects (*.rmp)"), kSuffix);
    return !path.isEmpty() && saveTo(path);
}

bool MainWindow::saveTo(const QString &path)
{
    QString error;
    if (!m_project.save(path, error)) {
        QMessageBox::critical(this, tr("Save project"), tr("Cannot save %1.\n%2").arg(QDir::toNativeSeparators(path), error));
        return false;
    }
    m_path = path;
    m_savedRevision = m_current.revision;
    m_mergeKey.clear();
    setWindowModified(false);
    updateTitle();
    updateStatus();
    addRecent(path);
    statusBar()->showMessage(tr("Saved %1").arg(QDir::toNativeSeparators(path)), 5000);
    return true;
}

void MainWindow::addRecent(const QString &path)
{
    QStringList recent = m_settings->value(QStringLiteral("recent")).toStringList();
    recent.removeAll(path);
    recent.prepend(path);
    m_settings->setValue(QStringLiteral("recent"), recent.mid(0, kMaxRecent));
    updateRecentMenu();
}

void MainWindow::updateRecentMenu()
{
    m_recentMenu->clear();
    for (const QString &path : m_settings->value(QStringLiteral("recent")).toStringList()) {
        QString text = QDir::toNativeSeparators(path);
        m_recentMenu->addAction(text.replace(u'&', QLatin1String("&&")), this, [this, path] {
            if (confirmDiscard())
                openFile(path);
        });
    }
    m_recentMenu->setEnabled(!m_recentMenu->isEmpty());
}

// ---- Structure

void MainWindow::editProject()
{
    ProjectDialog dialog(m_project.info, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_project.info = dialog.info();
    setModified();
    updateTitle();
    rebuildTree(currentComponent());
}

QString MainWindow::currentComponent() const
{
    const QTreeWidgetItem *item = m_tree->currentItem();
    return item ? item->data(0, Qt::UserRole).toString() : QString();
}

void MainWindow::rebuildTree(const QString &select)
{
    {
        const QSignalBlocker blocker(m_tree);
        m_tree->clear();
        auto *all = new QTreeWidgetItem(m_tree, {tr("Whole project")});
        QTreeWidgetItem *current = all;
        const std::function<void(QTreeWidgetItem *, const QString &)> add = [&](QTreeWidgetItem *parent, const QString &code) {
            const Component &c = *m_project.component(code);
            auto *item = new QTreeWidgetItem(QStringList{QStringLiteral("%1  %2").arg(c.code, c.name)});
            item->setData(0, Qt::UserRole, c.code);
            item->setToolTip(0, labelOf(componentKinds(), c.kind));
            if (parent)
                parent->addChild(item);
            else
                m_tree->addTopLevelItem(item);
            if (c.code == select)
                current = item;
            for (const QString &child : m_project.childComponents(code))
                add(item, child);
        };
        for (const QString &root : m_project.childComponents({}))
            add(nullptr, root);
        m_tree->expandAll();
        m_tree->setCurrentItem(current);
    }
    scopeChanged();
}

void MainWindow::selectComponent(const QString &code)
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, Qt::UserRole).toString() == code) { // "Whole project" has an empty code
            m_tree->setCurrentItem(*it);
            return;
        }
}

void MainWindow::scopeChanged()
{
    const Component *c = m_project.component(currentComponent());
    m_addComponent->setEnabled(!c || c->canHaveChildren());
    m_editComponent->setEnabled(c);
    m_removeComponent->setEnabled(c && !c->parent.isEmpty());
    for (int i = 0; i < m_pages->count(); ++i)
        static_cast<Page *>(m_pages->widget(i))->setScope(currentComponent());
    refreshPage();
}

void MainWindow::refreshPage()
{
    currentPage()->refresh();
    updateActions();
    updateStatus();
}

void MainWindow::navigate(const QString &id)
{
    const Requirement *r = m_project.requirement(id);
    const TestCase *t = m_project.test(id);
    if (!r && !t)
        return;
    const QString component = r ? r->component : t->component;
    if (!currentComponent().isEmpty() && currentComponent() != component)
        rebuildTree(component);
    if (r) {
        showPage(m_requirements);
        m_requirements->showItem(id);
    } else if (currentPage() == m_verification) { // undoing a result, for example
        m_verification->showItem(id);
    } else {
        showPage(m_tests);
        m_tests->showItem(id);
    }
}

void MainWindow::addComponent()
{
    Component c;
    c.parent = currentComponent();
    if (c.parent.isEmpty())
        c.parent = m_project.childComponents({}).first();
    ComponentDialog dialog(m_project, c, {}, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_project.components << dialog.component();
    setModified();
    rebuildTree(dialog.component().code);
}

void MainWindow::editComponent()
{
    const QString code = currentComponent();
    const Component *c = m_project.component(code);
    if (!c)
        return;
    ComponentDialog dialog(m_project, *c, code, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const Component edited = dialog.component();
    if (edited.code != code && !m_project.renameComponent(code, edited.code))
        return;
    *m_project.component(edited.code) = edited;
    setModified();
    rebuildTree(edited.code);
}

void MainWindow::removeComponent()
{
    const QString code = currentComponent();
    const Component *c = m_project.component(code);
    if (!c || c->parent.isEmpty())
        return;
    const QString parent = c->parent;
    const QStringList subtree = m_project.componentSubtree(code);
    int reqs = 0, tests = 0;
    for (const QString &s : subtree) {
        reqs += m_project.requirementsOf(s).size();
        tests += m_project.testsOf(s).size();
    }
    const QString question = tr("Delete %1?\nThis removes %2 component(s), %3 requirement(s) and %4 test(s).")
                                 .arg(code).arg(subtree.size()).arg(reqs).arg(tests);
    if (QMessageBox::warning(this, tr("Delete component"), question, QMessageBox::Yes | QMessageBox::Cancel,
                             QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    m_project.removeComponent(code);
    setModified();
    rebuildTree(parent);
}

// ---- Export

QString MainWindow::askExportPath(const QString &title, const QString &suggestion, const QString &filter,
                                  const QString &suffix)
{
    static const QRegularExpression unsafe(QStringLiteral("[\\\\/:*?\"<>|\\s]+"));
    const QString name = QString(suggestion).replace(unsafe, QStringLiteral("_")) + u'.' + suffix;
    QFileDialog dialog(this, title, m_path.isEmpty() ? QDir::homePath() : QFileInfo(m_path).path(), filter);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(suffix); // also covered by the overwrite confirmation
    dialog.selectFile(name);
    if (dialog.exec() != QDialog::Accepted)
        return {};
    QString path = dialog.selectedFiles().value(0);
    if (QFileInfo(path).suffix().compare(suffix, Qt::CaseInsensitive) == 0)
        return path;
    path += u'.' + suffix; // e.g. "design.v2"; the dialog has not asked about this name
    if (QFileInfo::exists(path)
        && QMessageBox::question(this, title, tr("%1 already exists. Replace it?").arg(QDir::toNativeSeparators(path)))
            != QMessageBox::Yes)
        return {};
    return path;
}

void MainWindow::exportDone(bool ok, const QString &path, const QString &error)
{
    const QString native = QDir::toNativeSeparators(path);
    if (!ok) {
        QMessageBox::critical(this, tr("Export"), tr("Cannot write %1.\n%2").arg(native, error));
        return;
    }
    QMessageBox box(QMessageBox::Information, tr("Export"), tr("Created %1").arg(native), QMessageBox::Close, this);
    const QPushButton *openButton = box.addButton(tr("Open file"), QMessageBox::ActionRole);
    box.exec();
    if (box.clickedButton() == openButton)
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void MainWindow::exportExcel()
{
    const QString path = askExportPath(tr("Export to Excel"), m_project.info.name, tr("Excel workbook (*.xlsx)"),
                                       QStringLiteral("xlsx"));
    if (path.isEmpty())
        return;
    QString error;
    const bool ok = exportProjectXlsx(m_project, path, error);
    exportDone(ok, path, error);
}

void MainWindow::exportSpecification()
{
    QString code = currentComponent();
    if (code.isEmpty())
        code = m_project.childComponents({}).first();
    const Component *c = m_project.component(code);
    const QString spec = specName(specKindFor(c->kind));
    const QString path = askExportPath(tr("Export %1 of %2").arg(spec, code),
                                       QStringLiteral("%1_%2_%3").arg(m_project.info.name, code, spec),
                                       tr("Word document (*.docx)"), QStringLiteral("docx"));
    if (path.isEmpty())
        return;
    QString error;
    const bool ok = exportSpec(m_project, code, {m_document->guidance()}, path, error);
    exportDone(ok, path, error);
}

void MainWindow::exportReport()
{
    currentPage()->commit();
    QString code = currentComponent();
    if (code.isEmpty())
        code = m_project.childComponents({}).first();
    ReportDialog dialog(*m_project.component(code), !m_project.childComponents(code).isEmpty(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    dialog.applyTo(*m_project.component(code));
    setModified(); // the texts are part of the project
    const QString path = askExportPath(tr("Export the test report of %1").arg(code),
                                       QStringLiteral("%1_%2_ATR").arg(m_project.info.name, code),
                                       tr("Word document (*.docx)"), QStringLiteral("docx"));
    if (path.isEmpty())
        return;
    QString error;
    const bool ok = exportAtr(m_project, code, {dialog.includeSubcomponents()}, path, error);
    exportDone(ok, path, error);
}

} // namespace rm
