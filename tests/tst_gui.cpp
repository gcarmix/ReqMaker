// Drives the real main window offscreen.
#include "gui/Dialogs.h"
#include "gui/MainWindow.h"
#include "gui/StructurePage.h"
#include "gui/Theme.h"
#include "gui/VerificationPage.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QGraphicsItem>
#include <QJsonObject>
#include <QLineEdit>
#include <QPushButton>
#include <QAction>
#include <QToolButton>
#include <QTest>
#include <QTimer>
#include <QMessageBox>
#include <QTreeWidget>
#include <functional>

using namespace rm;

static QString sampleFile() // the variable is for running the tests away from the source folder
{
    return qEnvironmentVariable("REQMAKER_SAMPLE", QStringLiteral(SAMPLE_FILE));
}

class TestGui : public QObject {
    Q_OBJECT

    template <class T>
    static T *visible(QWidget *root, const std::function<bool(T *)> &match)
    {
        for (T *w : root->findChildren<T *>())
            if (w->isVisible() && match(w))
                return w;
        return nullptr;
    }
    static QPushButton *button(QWidget *root, const QString &text)
    {
        return visible<QPushButton>(root, [&](QPushButton *b) { return b->text() == text; });
    }
    static void press(QWidget *root, const QString &text) // a ribbon or navigation button
    {
        auto *b = visible<QToolButton>(root, [&](QToolButton *t) { return t->text() == text; });
        QVERIFY2(b, qPrintable(text));
        QVERIFY2(b->isEnabled(), qPrintable(text));
        QTest::mouseClick(b, Qt::LeftButton);
    }
    static ItemTable *table(QWidget *root)
    {
        return visible<ItemTable>(root, [](ItemTable *) { return true; });
    }
    static QLineEdit *lineWith(QWidget *root, const QString &text)
    {
        return visible<QLineEdit>(root, [&](QLineEdit *e) { return e->text() == text; });
    }
    static void shot(QWidget &w, const QString &name)
    {
        const QString dir = qEnvironmentVariable("REQMAKER_TEST_OUTPUT");
        if (!dir.isEmpty())
            QVERIFY(w.grab().save(QDir(dir).filePath(name)));
    }

private slots:
    void initTestCase() { applyTheme(*qApp); }

    void browseEveryPage()
    {
        MainWindow w;
        w.resize(1400, 850);
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        auto *tree = w.findChild<QTreeWidget *>();
        const QStringList pages{"Structure", "Requirements", "Tests", "Verification", "Traceability", "Specification", "Checks"};
        for (int i = 0; i < pages.size(); ++i) {
            press(&w, pages[i]);
            QCoreApplication::processEvents();
            shot(w, QStringLiteral("page%1.png").arg(i));
            for (QTreeWidgetItemIterator it(tree); *it; ++it)
                tree->setCurrentItem(*it);
            tree->setCurrentItem(tree->topLevelItem(0));
        }
        QVERIFY(!w.isWindowModified()); // browsing must not change anything
    }

    void editRequirement()
    {
        MainWindow w;
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        press(&w, "Requirements");
        ItemTable *t = table(&w);
        QVERIFY(t->selectId("AIR-0001"));
        QLineEdit *title = lineWith(&w, "Endurance");
        QVERIFY(title);
        title->setFocus();
        QTest::keyClicks(title, " in flight");
        QCOMPARE(w.project().requirement("AIR-0001")->title, "Endurance in flight");
        QCOMPARE(t->currentId(), "AIR-0001");
        QVERIFY(w.isWindowModified());

        // Rename through the identifier field; links follow.
        QLineEdit *id = lineWith(&w, "AIR-0001");
        QVERIFY(id);
        id->setText("AIR-0100");
        QTest::keyClick(id, Qt::Key_Return);
        QVERIFY(w.project().requirement("AIR-0100"));
        QCOMPARE(t->currentId(), "AIR-0100");
        QVERIFY(w.project().requirement("FCS-0001")->parents.contains("AIR-0100"));

        // A verification method goes to the right requirement only.
        auto *box = visible<QCheckBox>(&w, [](QCheckBox *b) { return b->text() == "Inspection"; });
        QVERIFY(box && !box->isChecked());
        box->click();
        QVERIFY(w.project().requirement("AIR-0100")->verification.contains("inspection"));
        QVERIFY(t->selectId("AIR-0002"));
        QVERIFY(!box->isChecked());
        QVERIFY(!w.project().requirement("AIR-0002")->verification.contains("inspection"));
    }

    void createAndDelete()
    {
        MainWindow w;
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        press(&w, "Requirements");
        const int before = w.project().requirements.size();
        press(&w, "New requirement");
        QCOMPARE(w.project().requirements.size(), before + 1);
        QCOMPARE(table(&w)->currentId(), "UAV-0007");
        QTimer::singleShot(0, [] {
            auto *box = QApplication::activeModalWidget();
            if (auto *yes = box ? button(box, "&Yes") : nullptr)
                yes->click();
            else if (box)
                box->close();
        });
        press(&w, "Delete");
        QCOMPARE(w.project().requirements.size(), before);
        QVERIFY(!w.project().requirement("UAV-0007"));
    }

    void recordResult()
    {
        MainWindow w;
        w.resize(1400, 850);
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        press(&w, "Tests");
        QVERIFY(table(&w)->selectId("TST-0001"));
        press(&w, "Record result…"); // opens the same test on the Verification page
        QCOMPARE(table(&w)->currentId(), "TST-0001");
        const QDateTime before = QDateTime::currentDateTime().addSecs(-60);
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<RunDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *ok = dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
            QLineEdit *tester = nullptr;
            for (QLineEdit *e : dialog->findChildren<QLineEdit *>())
                if (e->placeholderText() == "Required")
                    tester = e;
            QVERIFY(tester);
            tester->clear();
            QVERIFY(!ok->isEnabled()); // a result needs a name
            tester->setText("Ada");
            QVERIFY(ok->isEnabled());
            shot(*dialog, "record.png");
            ok->click();
        });
        press(&w, "Passed");
        const TestCase *t = w.project().test("TST-0001");
        QCOMPARE(t->runs.size(), 1);
        QCOMPARE(t->status(), "passed");
        QCOMPARE(t->runs[0].tester, "Ada");
        QVERIFY(t->runs[0].time() >= before && t->runs[0].time() <= QDateTime::currentDateTime());
        QCOMPARE(table(&w)->currentId(), "TST-0001");
        press(&w, "Undo");
        QCOMPARE(w.project().test("TST-0001")->status(), "notrun");
        QVERIFY(visible<QToolButton>(&w, [](QToolButton *b) { return b->text() == "Edit result…"; })); // still on this page

        // Editing a record without changes leaves it as it was.
        QVERIFY(table(&w)->selectId("TST-0003"));
        const QJsonObject json = w.project().toJson();
        QTimer::singleShot(0, [] { qobject_cast<QDialog *>(QApplication::activeModalWidget())->accept(); });
        press(&w, "Edit result…");
        QCOMPARE(w.project().toJson(), json);
    }

    void pendingIdentifierIsCommittedOnCommand()
    {
        MainWindow w;
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        press(&w, "Requirements");
        QVERIFY(table(&w)->selectId("AIR-0001"));
        lineWith(&w, "AIR-0001")->setText("AIR-0200");
        for (QAction *a : w.actions())
            if (a->text() == "New requirement")
                a->trigger(); // as its shortcut does, without moving the focus
        QVERIFY(w.project().requirement("AIR-0200"));
        QVERIFY(!w.project().requirement("AIR-0001"));
    }

    void undoAndRedo()
    {
        MainWindow w;
        w.show();
        w.activateWindow(); // shortcuts only reach the active window
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QVERIFY(w.openFile(sampleFile()));
        const QJsonObject original = w.project().toJson();
        const auto content = [&] { // without the counters, which never go back
            QJsonObject o = w.project().toJson();
            o["counters"] = original["counters"];
            return o;
        };
        press(&w, "Requirements");
        QVERIFY(table(&w)->selectId("AIR-0001"));

        // Typing in one field is one step, and Ctrl+Z works inside the field.
        QLineEdit *title = lineWith(&w, "Endurance");
        title->setFocus();
        QTest::keyClicks(title, "abc");
        QTest::keyClick(title, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(w.project().requirement("AIR-0001")->title, "Endurance");
        QCOMPARE(title->text(), "Endurance");
        QVERIFY(!w.isWindowModified()); // back at the saved state
        QTest::keyClick(title, Qt::Key_Y, Qt::ControlModifier);
        QCOMPARE(w.project().requirement("AIR-0001")->title, "Enduranceabc");
        QVERIFY(w.isWindowModified());

        // A different field, a rename and a status are separate steps.
        press(&w, "Draft");
        QLineEdit *id = lineWith(&w, "AIR-0001");
        id->setText("AIR-0300");
        QTest::keyClick(id, Qt::Key_Return);
        press(&w, "New requirement");
        QVERIFY(w.project().requirement("UAV-0007"));

        press(&w, "Undo");
        QVERIFY(!w.project().requirement("UAV-0007"));
        press(&w, "Undo");
        QVERIFY(w.project().requirement("AIR-0001"));
        QVERIFY(w.project().requirement("FCS-0001")->parents.contains("AIR-0001"));
        QCOMPARE(table(&w)->currentId(), "AIR-0001"); // the affected item is shown
        QCOMPARE(w.project().requirement("AIR-0001")->status, "draft");
        press(&w, "Undo");
        QCOMPARE(w.project().requirement("AIR-0001")->status, "approved");
        press(&w, "Undo");
        QCOMPARE(content(), original);
        QVERIFY(!w.isWindowModified());
        auto *undo = visible<QToolButton>(&w, [](QToolButton *b) { return b->text() == "Undo"; });
        QVERIFY(!undo->isEnabled());

        // Redo everything; a new change then discards what could be redone.
        for (int i = 0; i < 4; ++i)
            press(&w, "Redo");
        QVERIFY(w.project().requirement("UAV-0007"));
        press(&w, "Undo");
        press(&w, "New requirement");
        QVERIFY(w.project().requirement("UAV-0008")); // undoing does not free UAV-0007
        auto *redo = visible<QToolButton>(&w, [](QToolButton *b) { return b->text() == "Redo"; });
        QVERIFY(!redo->isEnabled());
    }

    void addTestFromRequirement()
    {
        MainWindow w;
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        for (const bool ribbon : {true, false}) {
            const QString req = ribbon ? "UAV-0001" : "AIR-0002"; // verified by demonstration, by test
            const QString expected = ribbon ? "TST-0006" : "TST-0007";
            press(&w, "Requirements");
            QVERIFY(table(&w)->selectId(req));
            shot(w, "addtest.png");
            if (ribbon)
                press(&w, "Add test");
            else
                button(&w, "Add test")->click();
            const TestCase *t = w.project().test(expected);
            QVERIFY(t);
            QCOMPARE(t->requirements, QStringList{req});
            QCOMPARE(t->component, req.left(3));
            QCOMPARE(t->method, ribbon ? "demonstration" : "test");
            QCOMPARE(table(&w)->currentId(), expected); // open on the Tests page, ready to be written
        }
        press(&w, "Undo"); // creating and linking are one step
        QVERIFY(!w.project().test("TST-0007"));
        QVERIFY(w.project().test("TST-0006"));
    }

    void structureDiagram()
    {
        MainWindow w;
        w.resize(1200, 700);
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        auto *view = w.findChild<StructureView *>();
        QVERIFY(view->isVisible());
        const auto click = [&](const QString &code) {
            for (QGraphicsItem *item : view->scene()->items())
                if (item->data(0).toString() == code) {
                    const QPoint at = view->mapFromScene(item->sceneBoundingRect().center());
                    QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, at);
                    return;
                }
            QFAIL("card not found");
        };
        click("FCS");
        press(&w, "Requirements");
        QCOMPARE(table(&w)->currentId(), "FCS-0001");
        press(&w, "Structure");
        QTest::keyClick(view, Qt::Key_Down);
        press(&w, "Requirements");
        QCOMPARE(table(&w)->currentId(), "GCS-0001");
        press(&w, "Structure");
        QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, view->viewport()->rect().bottomRight() - QPoint(5, 5));
        press(&w, "Requirements");
        QCOMPARE(table(&w)->model()->rowCount(), 15);
    }

    void openRequestedByDesktop() // a double-clicked file on macOS
    {
        MainWindow w;
        w.show();
        QDialog dialog(&w);
        dialog.setModal(true);
        dialog.show();
        w.openRequested(sampleFile());
        QVERIFY(w.project().requirements.isEmpty()); // not while a dialog is open
        dialog.close();
        w.openRequested(sampleFile());
        QVERIFY(!w.project().requirements.isEmpty());

        const int count = w.project().requirements.size();
        press(&w, "Requirements");
        press(&w, "New requirement");
        QCOMPARE(w.project().requirements.size(), count + 1);
        QTimer::singleShot(0, [] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box);
            box->button(QMessageBox::Cancel)->click();
        });
        w.openRequested(sampleFile());
        QCOMPARE(w.project().requirements.size(), count + 1); // cancelled: the change is kept
    }

    void parentPickerExcludesCycles()
    {
        MainWindow w;
        w.show();
        QVERIFY(w.openFile(sampleFile()));
        press(&w, "Requirements");
        QVERIFY(table(&w)->selectId("AIR-0003"));
        QStringList offered;
        QTimer::singleShot(0, [&] {
            auto *dialog = qobject_cast<LinkDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *list = dialog->findChild<QListWidget *>();
            for (int i = 0; i < list->count(); ++i) {
                offered << list->item(i)->data(Qt::UserRole).toString();
                if (offered.last() == "UAV-0001")
                    list->item(i)->setCheckState(Qt::Checked);
            }
            dialog->accept();
        });
        button(&w, "Edit links…")->click();
        QVERIFY(!offered.contains("AIR-0003"));
        QVERIFY(!offered.contains("FCS-0002")); // derived from AIR-0003
        QCOMPARE(w.project().requirement("AIR-0003")->parents, (QStringList{"UAV-0001", "UAV-0004"}));
    }
};

QTEST_MAIN(TestGui)
#include "tst_gui.moc"
