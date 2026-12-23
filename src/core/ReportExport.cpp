#include "ReportExport.h"
#include "DocxBuilder.h"
#include "SpecExport.h"
#include "Standard.h"

#include <algorithm>

namespace rm {

namespace {

const auto kNone = QStringLiteral("\u2013");

QString orNone(const QString &text)
{
    return text.trimmed().isEmpty() ? kNone : text;
}

class ReportWriter {
public:
    ReportWriter(const Project &p, const Component &c, const ReportOptions &o) : m_p(p), m_c(c)
    {
        const QStringList codes = o.includeSubcomponents ? p.componentSubtree(c.code) : QStringList{c.code};
        for (const QString &code : codes) {
            m_components << p.component(code);
            m_tests << p.testsOf(code);
            m_reqs << p.requirementsOf(code);
        }
    }

    bool write(const QString &path, QString &error)
    {
        writeCover(m_doc, m_p, m_c, QStringLiteral("Acceptance Test Report"), QStringLiteral("ATR"));
        scope();
        references();
        overview();
        details();
        log();
        m_doc.heading(1, QStringLiteral("Notes"));
        text(report::notes, QStringLiteral("There are no notes."));
        approval();
        return m_doc.save(path, error);
    }

private:
    int count(const QString &status) const
    {
        return std::count_if(m_tests.begin(), m_tests.end(), [&](const TestCase *t) { return t->status() == status; });
    }

    void text(const QString &key, const QString &fallback)
    {
        const QString own = m_c.sections.value(key).trimmed();
        m_doc.paragraph(own.isEmpty() ? fallback : own);
    }

    void scope()
    {
        m_doc.heading(1, QStringLiteral("Scope"));
        m_doc.heading(2, QStringLiteral("Identification"));
        m_doc.paragraph(QStringLiteral("This Acceptance Test Report applies to the %1 (%2), version %3.")
                            .arg(m_c.name, m_c.code, m_p.info.version));
        if (m_components.size() > 1) {
            QStringList below;
            for (const Component *c : m_components)
                if (c != m_components.first())
                    below << QStringLiteral("%1 (%2)").arg(c->name, c->code);
            m_doc.paragraph(QStringLiteral("It includes the tests of: %1.").arg(below.join(QStringLiteral(", "))));
        }
        m_doc.heading(2, QStringLiteral("System overview"));
        const QString overview = m_c.sections.value(QStringLiteral("overview")).trimmed();
        m_doc.paragraph(orNone(overview.isEmpty() ? m_c.description : overview));
        m_doc.heading(2, QStringLiteral("Document overview"));
        m_doc.paragraph(QStringLiteral(
            "This document records the results of the tests performed on the item and the resulting verification status of "
            "its requirements. Its structure is based on the Software Test Report (DI-IPSC-81440) of MIL-STD-498."));
    }

    void references()
    {
        m_doc.heading(1, QStringLiteral("Referenced documents"));
        for (const Component *c : m_components) {
            const SpecKind kind = specKindFor(c->kind);
            const QString number = documentNumber(m_p, *c, specName(kind));
            m_doc.paragraph((number.isEmpty() ? QString() : number + QStringLiteral(", "))
                            + QStringLiteral("%1 for the %2").arg(specLongName(kind), c->name));
        }
    }

    void overview()
    {
        m_doc.heading(1, QStringLiteral("Overview of test results"));
        m_doc.heading(2, QStringLiteral("Overall assessment"));
        const int total = m_tests.size(), passed = count(QStringLiteral("passed"));
        QString summary = QStringLiteral("%1 of %2 tests passed.").arg(passed).arg(total);
        QVector<TestRun> runs;
        for (const TestCase *t : m_tests)
            for (const TestRun &r : t->runs)
                if (r.time().isValid())
                    runs << r;
        if (!runs.isEmpty()) {
            const auto [first, last] = std::minmax_element(runs.begin(), runs.end(), [](const TestRun &a, const TestRun &b) {
                return a.time() < b.time();
            });
            summary += QStringLiteral(" The tests were performed between %1 and %2.")
                           .arg(first->time().toString(QStringLiteral("yyyy-MM-dd")),
                                last->time().toString(QStringLiteral("yyyy-MM-dd")));
        }
        m_doc.paragraph(summary);
        text(report::assessment, {});

        Table t{QStringLiteral("Summary of results"), {"Result", "Number of tests", "Tests"}, {}, {20, 20, 60}};
        for (const Choice &s : testStatuses()) {
            QStringList ids;
            for (const TestCase *c : m_tests)
                if (c->status() == s.key)
                    ids << c->id;
            t.rows << QStringList{s.label, QString::number(ids.size()), orNone(ids.join(QStringLiteral(", ")))};
        }
        m_doc.table(t);

        m_doc.heading(2, QStringLiteral("Impact of test environment"));
        text(report::environment, QStringLiteral("No impact of the test environment on the results was reported."));
        m_doc.heading(2, QStringLiteral("Recommended improvements"));
        text(report::recommendations, QStringLiteral("No recommended improvements were reported."));

        m_doc.heading(2, QStringLiteral("Verification status of requirements"));
        if (m_reqs.isEmpty()) {
            m_doc.paragraph(QStringLiteral("No requirements are defined."));
            return;
        }
        const auto verification = verificationIndex(m_p);
        const auto tests = m_p.testIndex();
        int verified = 0;
        Table r{QStringLiteral("Requirements"), {"Requirement", "Title", "Status", "Verified on", "Tests"}, {},
                {17, 34, 17, 17, 15}};
        for (const Requirement *q : m_reqs) {
            const RequirementVerification v = verification.value(q->id);
            const bool done = v.state == RequirementVerification::Verified;
            verified += done;
            r.rows << QStringList{q->id, q->title, v.stateText(),
                                  !done ? kNone : v.when.isEmpty() ? QStringLiteral("Not recorded") : v.when,
                                  orNone(tests.value(q->id).join(u'\n'))};
        }
        m_doc.paragraph(QStringLiteral("%1 of %2 requirements are verified. A requirement is verified when the latest result "
                                       "of every test linked to it is \"Passed\".").arg(verified).arg(m_reqs.size()));
        m_doc.table(r);
    }

    void details()
    {
        m_doc.heading(1, QStringLiteral("Detailed test results"));
        if (m_tests.isEmpty())
            m_doc.paragraph(QStringLiteral("No tests are defined."));
        for (const TestCase *t : m_tests) {
            m_doc.heading(2, t->title.isEmpty() ? t->id : QStringLiteral("%1 %2").arg(t->id, t->title));
            const TestRun last = t->runs.isEmpty() ? TestRun() : t->runs.last();
            const auto when = !t->runs.isEmpty() && !last.time().isValid() ? QStringLiteral("Not recorded") : last.whenText(true);
            m_doc.table({QStringLiteral("Result of %1").arg(t->id),
                         {"Item", "Description"},
                         {{"Result", labelOf(testStatuses(), t->status())},
                          {"Date and time", orNone(when)},
                          {"Performed by", orNone(last.tester)},
                          {"Witnessed by", orNone(last.witness)},
                          {"Version tested", orNone(last.itemVersion)},
                          {"Qualification method", labelOf(verificationMethods(), t->method)},
                          {"Verified requirements", orNone(t->requirements.join(QStringLiteral(", ")))},
                          {"Procedure", orNone(t->procedure)},
                          {"Expected result", orNone(t->expected)},
                          {"Actual result", orNone(last.actual)}},
                         {25, 75}});
        }
    }

    void log()
    {
        m_doc.heading(1, QStringLiteral("Test log"));
        struct Entry { const TestCase *test; const TestRun *run; };
        QVector<Entry> entries;
        for (const TestCase *t : m_tests)
            for (const TestRun &r : t->runs)
                entries.append({t, &r});
        if (entries.isEmpty()) {
            m_doc.paragraph(QStringLiteral("No test results have been recorded."));
            return;
        }
        std::stable_sort(entries.begin(), entries.end(),
                         [](const Entry &a, const Entry &b) { return runBefore(*a.run, *b.run); });
        Table t{QStringLiteral("Test executions in chronological order"),
                {"Date and time", "Test", "Result", "Performed by", "Witnessed by", "Version"}, {}, {22, 16, 12, 20, 20, 12}};
        for (const Entry &e : std::as_const(entries))
            t.rows << QStringList{e.run->time().isValid() ? e.run->whenText(true) : QStringLiteral("Not recorded"), e.test->id,
                                  labelOf(testStatuses(), e.run->result), orNone(e.run->tester), orNone(e.run->witness),
                                  orNone(e.run->itemVersion)};
        m_doc.table(t);
    }

    void approval()
    {
        m_doc.heading(1, QStringLiteral("Approval"));
        const auto blank = QStringLiteral("\n\n");
        m_doc.table({QStringLiteral("Signatures"),
                     {"Role", "Name", "Signature", "Date"},
                     {{"Test responsible" + blank, "", "", ""},
                      {"Quality assurance" + blank, "", "", ""},
                      {"Customer representative" + blank, "", "", ""}},
                     {25, 28, 30, 17}});
    }

    const Project &m_p;
    const Component &m_c;
    QVector<const Component *> m_components;
    QVector<const TestCase *> m_tests;
    QVector<const Requirement *> m_reqs;
    DocxBuilder m_doc;
};

} // namespace

bool exportAtr(const Project &p, const QString &code, const ReportOptions &options, const QString &path, QString &error)
{
    const Component *c = p.component(code);
    if (!c) {
        error = QStringLiteral("Unknown component \"%1\".").arg(code);
        return false;
    }
    return ReportWriter(p, *c, options).write(path, error);
}

} // namespace rm
