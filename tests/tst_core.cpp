#include "core/Project.h"
#include "core/ReportExport.h"
#include "core/SpecExport.h"
#include "core/Standard.h"
#include "core/Trace.h"
#include "core/XlsxExport.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace rm;

static QString sampleFile() // the variable is for running the tests away from the source folder
{
    return qEnvironmentVariable("REQMAKER_SAMPLE", QStringLiteral(SAMPLE_FILE));
}

class TestCore : public QObject {
    Q_OBJECT

    static Project sample()
    {
        Project p = Project::createNew("Demo", "SYS", "Demo system");
        Component sub;
        sub.code = "NAV";
        sub.name = "Navigation";
        sub.parent = "SYS";
        p.components << sub;
        p.addRequirement("SYS"); // SYS-0001
        p.addRequirement("NAV"); // NAV-0001
        p.addTest("NAV");        // TST-0001
        p.requirement("NAV-0001")->parents = QStringList{"SYS-0001"};
        p.test("TST-0001")->requirements = QStringList{"NAV-0001", "SYS-0001"};
        return p;
    }

    static bool parse_(const QJsonObject &o, Project &p, QString &error)
    {
        QStringList warnings;
        return Project::fromJson(o, p, error, warnings);
    }

private slots:
    void identifiersAreUniqueAndNeverReused()
    {
        Project p = sample();
        const QString second = p.addRequirement("SYS");
        QCOMPARE(second, "SYS-0002");
        p.removeRequirement(second);
        QCOMPARE(p.addRequirement("SYS"), "SYS-0003");
        QVERIFY(!p.renameRequirement("SYS-0003", "nav-0001")); // case-insensitive
        QVERIFY(!p.renameRequirement("SYS-0003", "TST-0001")); // shared with tests
        QVERIFY(!p.renameRequirement("SYS-0003", "has space"));
        QVERIFY(!p.renameRequirement("SYS-0003", ""));
        QVERIFY(p.renameRequirement("SYS-0003", "SYS-0004"));
        QCOMPARE(p.addRequirement("SYS"), "SYS-0005"); // skips the manual one

        p.removeRequirement("SYS-0005"); // also across save and load
        Project q;
        QString error;
        QVERIFY2(parse_(p.toJson(), q, error), qPrintable(error));
        QCOMPARE(q.addRequirement("SYS"), "SYS-0006");
    }

    void renamingFollowsLinks()
    {
        Project p = sample();
        QVERIFY(p.renameRequirement("SYS-0001", "TOP-1"));
        QCOMPARE(p.requirement("NAV-0001")->parents, QStringList{"TOP-1"});
        QVERIFY(p.test("TST-0001")->requirements.contains("TOP-1"));
        QVERIFY(p.renameComponent("SYS", "ROOT"));
        QCOMPARE(p.component("NAV")->parent, "ROOT");
        QCOMPARE(p.requirement("TOP-1")->component, "ROOT");
        QVERIFY(!p.renameComponent("ROOT", "nav"));
    }

    void removalCleansLinks()
    {
        Project p = sample();
        p.removeRequirement("SYS-0001");
        QVERIFY(p.requirement("NAV-0001")->parents.isEmpty());
        QCOMPARE(p.test("TST-0001")->requirements, QStringList{"NAV-0001"});

        p = sample();
        p.removeComponent("NAV");
        QCOMPARE(p.components.size(), 1);
        QCOMPARE(p.requirements.size(), 1);
        QVERIFY(p.tests.isEmpty());
    }

    void traceability()
    {
        Project p = sample();
        QCOMPARE(p.derivedClosure("SYS-0001"), QStringList{"NAV-0001"});
        const Table fwd = forwardMatrix(p, "SYS");
        QCOMPARE(fwd.rows.size(), 1);
        QVERIFY(fwd.rows[0][3].contains("NAV-0001"));
        QVERIFY(fwd.rows[0][4].contains("TST-0001"));
        const Table rev = reverseMatrix(p, "NAV");
        QVERIFY(rev.rows[0][3].contains("SYS-0001"));
        QVERIFY(testReverseMatrix(p).rows[0][4].contains("SYS-0001"));
        const Table grid = derivedGrid(p);
        QCOMPARE(grid.headers, (QStringList{"Requirement", "NAV-0001"}));
        QCOMPARE(grid.rows, (QVector<QStringList>{{"NAV-0001", ""}, {"SYS-0001", "X"}}));
    }

    void naturalOrder()
    {
        QStringList ids{"A-10", "A-9", "A-0002", "B-1", "A-2-b"};
        std::sort(ids.begin(), ids.end(), idLess);
        QCOMPARE(ids, (QStringList{"A-0002", "A-2-b", "A-9", "A-10", "B-1"}));
    }

    void jsonRoundTrip()
    {
        QTemporaryDir dir;
        Project p, q;
        QString error;
        QStringList warnings;
        QVERIFY2(Project::load(sampleFile(), p, error, warnings), qPrintable(error));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCOMPARE(p.requirements.size(), 15);
        const QString path = dir.filePath("p.json");
        QVERIFY2(p.save(path, error), qPrintable(error));
        QVERIFY2(Project::load(path, q, error, warnings), qPrintable(error));
        QCOMPARE(q.toJson(), p.toJson());
        QVERIFY(!p.save(dir.filePath("missing/p.json"), error));
    }

    void headerIdentifiesTheFile()
    {
        Project p = sample(), q;
        const QByteArray text = p.toFile();
        QVERIFY2(text.startsWith("{\n    \"header\": {\n        \"format\": \"ReqMaker\","), text.left(80).constData());
        QJsonParseError parse;
        const QJsonObject o = QJsonDocument::fromJson(text, &parse).object();
        QCOMPARE(parse.error, QJsonParseError::NoError);
        QCOMPARE(o, p.toJson());

        QString error;
        QJsonObject other = o;
        other["header"] = QJsonObject{{"format", "Something else"}};
        QVERIFY(!parse_(other, q, error));
        QVERIFY(error.contains("not a ReqMaker"));
        other.remove("header");
        QVERIFY(!parse_(other, q, error));
        other["format"] = "ReqMaker"; // files written before the header existed
        other["formatVersion"] = 1;
        QVERIFY2(parse_(other, q, error), qPrintable(error));
        QCOMPARE(q.toJson(), p.toJson());
    }

    // The demo has to stay complete: every paragraph written and every link in place.
    void demoIsComplete()
    {
        Project p;
        QString error;
        QStringList warnings;
        const QString path = QFileInfo(sampleFile()).dir().filePath("water-purification-demo.rmp");
        QVERIFY2(Project::load(path, p, error, warnings), qPrintable(error));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QStringList problems;
        for (const Component &c : std::as_const(p.components))
            for (const Section &s : specSections()) {
                const bool written = !c.sections.value(s.key).isEmpty() || !defaultSectionText(p, c, s.key).isEmpty();
                bool filled = s.role == SectionRole::Container || s.role == SectionRole::Traceability || written;
                for (const Requirement &r : std::as_const(p.requirements))
                    filled |= r.component == c.code && r.type == s.key;
                if (!filled)
                    problems << c.code + ": " + s.title(SpecKind::Sss);
            }
        const auto tests = p.testIndex();
        for (const Requirement &r : std::as_const(p.requirements))
            if (!tests.contains(r.id))
                problems << r.id + ": no test";
        for (const Finding &f : checkProject(p))
            if (!f.message.startsWith("The latest result is")) // one failed and one blocked test on purpose
                problems << f.item + ": " + f.message;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));

        const QString kept = qEnvironmentVariable("REQMAKER_TEST_OUTPUT");
        for (const Component &c : std::as_const(p.components))
            if (!kept.isEmpty())
                QVERIFY(exportSpec(p, c.code, {true}, kept + "/demo-" + c.code + ".docx", error));
        if (!kept.isEmpty())
            QVERIFY(exportAtr(p, "WPU", {true}, kept + "/demo-ATR.docx", error));
    }

    void damagedFilesAreRejected()
    {
        const QJsonObject good = sample().toJson();
        Project p;
        QString error;
        QVERIFY(!parse_({}, p, error));

        QJsonObject bad = good;
        bad["header"] = QJsonObject{{"format", "ReqMaker"}, {"formatVersion", 99}};
        QVERIFY(!parse_(bad, p, error));

        bad = good; // duplicate identifier
        QJsonArray reqs = good["requirements"].toArray();
        reqs.append(reqs[0]);
        bad["requirements"] = reqs;
        QVERIFY(!parse_(bad, p, error));
        QVERIFY(error.contains("SYS-0001"));

        bad = good; // SYS-0001 <-> NAV-0001
        reqs = good["requirements"].toArray();
        QJsonObject r = reqs[0].toObject();
        r["parents"] = QJsonArray{"NAV-0001"};
        reqs[0] = r;
        bad["requirements"] = reqs;
        QVERIFY(!parse_(bad, p, error));
        QVERIFY(error.contains("cycle"));

        bad = good; // component cycle
        QJsonArray comps = good["components"].toArray();
        for (const auto &[code, parent] : {std::pair{"A", "B"}, std::pair{"B", "A"}})
            comps.append(QJsonObject{{"code", code}, {"parent", parent}, {"kind", "subsystem"}});
        bad["components"] = comps;
        QVERIFY(!parse_(bad, p, error));

        bad = good; // a dangling link is repaired
        reqs = good["requirements"].toArray();
        r = reqs[1].toObject();
        r["parents"] = QJsonArray{"GONE-1", "SYS-0001"};
        reqs[1] = r;
        bad["requirements"] = reqs;
        QStringList warnings;
        QVERIFY(Project::fromJson(bad, p, error, warnings));
        QCOMPARE(warnings.size(), 1);
        QCOMPARE(p.requirement("NAV-0001")->parents, QStringList{"SYS-0001"});
    }

    void verification()
    {
        Project p = sample();
        QCOMPARE(verificationSummary(p).requirements, 2);
        QCOMPARE(verificationSummary(p).verified, 0);
        p.test("TST-0001")->addRun({"passed", "2026-12-20T10:00:00+01:00", "Tester", {}, {}, {}});
        QCOMPARE(verificationSummary(p).verified, 2);
        const QString second = p.addTest("SYS");
        p.test(second)->requirements = QStringList{"SYS-0001"};
        p.test(second)->addRun({"failed", "2026-12-20T10:00:00+01:00", "Tester", {}, {}, {}});
        QCOMPARE(verificationSummary(p, "SYS").verified, 0);
        QCOMPARE(verificationSummary(p, "SYS").failed, 1);
        QCOMPARE(verificationSummary(p, "NAV").verified, 1);
    }

    void testRecords()
    {
        Project p = sample();
        TestCase &t = *p.test("TST-0001");
        QCOMPARE(t.status(), "notrun");
        QCOMPARE(verificationIndex(p)["SYS-0001"].text(), "Not verified");
        t.addRun({"passed", "2026-12-20T10:00:00+01:00", "Ada", "Bob", "1.0", "fine"});
        QCOMPARE(verificationIndex(p)["SYS-0001"].text(), "Verified 2026-12-20 10:00");
        // 08:30 UTC is earlier than 10:00+01:00: entered later, but it is not the latest result.
        t.addRun({"failed", "2026-12-20T08:30:00Z", "Ada", {}, "1.0", {}});
        QCOMPARE(t.status(), "passed");
        QCOMPARE(t.runs.first().result, "failed");
        QCOMPARE(t.runs.last().whenText(true), "2026-12-20 10:00 (UTC+01:00)");
        QCOMPARE(testRunsTable(p).rows.size(), 2);

        // A requirement is verified on the date of the last test that completes it.
        const QString second = p.addTest("SYS");
        p.test(second)->requirements = QStringList{"SYS-0001"};
        QCOMPARE(verificationIndex(p)["SYS-0001"].state, RequirementVerification::Incomplete);
        p.test(second)->addRun({"passed", "2026-12-22T09:00:00+01:00", "Ada", {}, {}, {}});
        QCOMPARE(verificationIndex(p)["SYS-0001"].when, "2026-12-22 09:00");
        QCOMPARE(verificationIndex(p)["NAV-0001"].when, "2026-12-20 10:00");

        Project q;
        QString error;
        QVERIFY2(parse_(p.toJson(), q, error), qPrintable(error));
        QCOMPARE(q.toJson(), p.toJson());
    }

    void statusOfVersion1IsKeptWithoutInventingADate()
    {
        QJsonObject o = sample().toJson();
        QJsonArray tests = o["tests"].toArray();
        QJsonObject t = tests[0].toObject();
        t.remove("runs");
        t["status"] = "passed";
        tests[0] = t;
        o["tests"] = tests;
        o["header"] = QJsonObject{{"format", "ReqMaker"}, {"formatVersion", 1}};
        Project p;
        QString error;
        QVERIFY2(parse_(o, p, error), qPrintable(error));
        QCOMPARE(p.test("TST-0001")->status(), "passed");
        QVERIFY(p.test("TST-0001")->runs[0].when.isEmpty());
        QCOMPARE(verificationIndex(p)["SYS-0001"].text(), "Verified, date not recorded");
        bool flagged = false;
        for (const Finding &f : checkProject(p))
            flagged |= f.item == "TST-0001" && f.message.contains("when or by whom");
        QVERIFY(flagged);
    }

    void checks()
    {
        Project p = sample();
        const auto has = [&](const QString &id, const QString &part) {
            for (const Finding &f : checkProject(p))
                if (f.item == id && f.message.contains(part))
                    return true;
            return false;
        };
        QVERIFY(has("SYS-0001", "no text"));
        QVERIFY(!has("SYS-0001", "Not traced"));
        QVERIFY(!has("NAV-0001", "Not traced"));
        p.requirement("NAV-0001")->parents.clear();
        QVERIFY(has("NAV-0001", "Not traced"));
        QVERIFY(has("SYS-0001", "No lower-level"));
        p.requirement("SYS-0001")->text = "The system must work.";
        QVERIFY(has("SYS-0001", "shall"));
    }

    // With REQMAKER_TEST_OUTPUT set, the files are kept there for inspection.
    void exports()
    {
        QTemporaryDir temp;
        const QString kept = qEnvironmentVariable("REQMAKER_TEST_OUTPUT");
        const QString dir = kept.isEmpty() ? temp.path() : kept;
        Project p;
        QString error;
        QStringList warnings;
        QVERIFY(Project::load(sampleFile(), p, error, warnings));
        p.requirement("UAV-0001")->rationale = QString("<b> & \"%1\" ") + QChar(1) + " =1+1";
        QVERIFY2(exportProjectXlsx(p, dir + "/project.xlsx", error), qPrintable(error));
        for (const Component &c : std::as_const(p.components)) {
            QVERIFY2(exportSpec(p, c.code, {true}, dir + '/' + c.code + ".docx", error), qPrintable(error));
            QVERIFY2(exportSpec(p, c.code, {false}, dir + '/' + c.code + "-plain.docx", error), qPrintable(error));
        }
        QVERIFY2(exportAtr(p, "UAV", {true}, dir + "/ATR.docx", error), qPrintable(error));
        QVERIFY2(exportAtr(p, "AIR", {false}, dir + "/ATR-empty.docx", error), qPrintable(error));
        QFile f(dir + "/UAV.docx");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.read(4) == QByteArray("PK\x03\x04", 4));
        QVERIFY(!exportSpec(p, "NOPE", {}, dir + "/x.docx", error));
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "tst_core.moc"
