#include "Trace.h"
#include "Standard.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace rm {

namespace {

const auto kMark = QStringLiteral("X");

// "ID  Title" for each requirement, one per line.
QHash<QString, QString> requirementLabels(const Project &p)
{
    QHash<QString, QString> out;
    for (const Requirement &r : p.requirements)
        out[r.id] = r.title.isEmpty() ? r.id : r.id + QStringLiteral("  ") + r.title;
    return out;
}

QHash<QString, QString> testLabels(const Project &p)
{
    QHash<QString, QString> out;
    for (const TestCase &t : p.tests)
        out[t.id] = QStringLiteral("%1  %2 [%3]").arg(t.id, t.title, labelOf(testStatuses(), t.status()));
    return out;
}

QString join(const QStringList &ids, const QHash<QString, QString> &labels)
{
    QStringList out;
    for (const QString &id : ids)
        out << labels.value(id, id);
    return out.join(u'\n');
}

bool isTopLevel(const Project &p, const Requirement &r)
{
    const Component *c = p.component(r.component);
    return c && c->parent.isEmpty();
}

Table grid(const Project &p, const QString &scope, const QString &title, const QMap<QString, QStringList> &index)
{
    Table t{title, {QStringLiteral("Requirement")}, {}, {14}};
    const auto reqs = p.requirementsOf(scope);
    QStringList columns;
    QSet<QString> seen;
    for (const Requirement *r : reqs)
        for (const QString &target : index.value(r->id))
            if (!seen.contains(target)) {
                seen << target;
                columns << target;
            }
    std::sort(columns.begin(), columns.end(), idLess);
    t.headers << columns;
    for (const Requirement *r : reqs) {
        const QStringList targets = index.value(r->id);
        QStringList row{r->id};
        for (const QString &c : std::as_const(columns))
            row << (targets.contains(c) ? kMark : QString());
        t.rows << row;
    }
    return t;
}

} // namespace

Table projectInfoTable(const Project &p)
{
    const ProjectInfo &i = p.info;
    return {QStringLiteral("Project"),
            {"Property", "Value"},
            {{"Project name", i.name},
             {"Document number", i.documentNumber},
             {"Version", i.version},
             {"Date", i.date},
             {"Contract number", i.contractNumber},
             {"CDRL item", i.cdrlItem},
             {"Prepared for", i.preparedFor},
             {"Prepared by", i.preparedBy},
             {"Classification", i.classification},
             {"Distribution statement", i.distribution},
             {"Components", QString::number(p.components.size())},
             {"Requirements", QString::number(p.requirements.size())},
             {"Tests", QString::number(p.tests.size())}},
            {24, 70}};
}

Table requirementsTable(const Project &p, const QString &scope)
{
    Table t{QStringLiteral("Requirements"),
            {"ID", "Component", "Title", "Requirement", "Type", "Capability / interface", "Verification",
             "Criticality", "Status", "Traces to", "Rationale", "Source", "Verification status"},
            {},
            {14, 12, 28, 60, 30, 24, 20, 12, 12, 16, 36, 24, 28}};
    const auto verification = verificationIndex(p);
    for (const Requirement *r : p.requirementsOf(scope))
        t.rows << QStringList{r->id,
                              r->component,
                              r->title,
                              r->text,
                              labelOf(requirementTypes(), r->type),
                              typeIsGrouped(r->type) ? r->group : QString(),
                              labelsOf(verificationMethods(), r->verification),
                              labelOf(criticalities(), r->criticality),
                              labelOf(requirementStatuses(), r->status),
                              r->parents.join(u'\n'),
                              r->rationale,
                              r->source,
                              verification.value(r->id).text()};
    return t;
}

Table verificationTable(const Project &p, const QString &scope)
{
    Table t{QStringLiteral("Verification"),
            {"ID", "Component", "Title", "Result", "Date", "Performed by", "Witnessed by", "Version", "Runs"},
            {},
            {14, 12, 30, 12, 20, 20, 20, 12, 8}};
    for (const TestCase *c : p.testsOf(scope)) {
        const TestRun last = c->runs.isEmpty() ? TestRun() : c->runs.last();
        t.rows << QStringList{c->id, c->component, c->title, labelOf(testStatuses(), c->status()), last.whenText(),
                              last.tester, last.witness, last.itemVersion, QString::number(c->runs.size())};
    }
    return t;
}

Table testRunsTable(const Project &p, const QString &scope)
{
    Table t{QStringLiteral("Test results"),
            {"Test", "Component", "Title", "Date and time", "Result", "Performed by", "Witnessed by", "Version tested",
             "Actual result"},
            {},
            {14, 12, 30, 28, 12, 22, 22, 16, 50}};
    for (const TestCase *c : p.testsOf(scope))
        for (const TestRun &r : c->runs)
            t.rows << QStringList{c->id, c->component, c->title, r.whenText(true), labelOf(testStatuses(), r.result),
                                  r.tester, r.witness, r.itemVersion, r.actual};
    return t;
}

Table testsTable(const Project &p, const QString &scope)
{
    Table t{QStringLiteral("Tests"),
            {"ID", "Component", "Title", "Method", "Procedure", "Expected result", "Status", "Verifies"},
            {},
            {14, 12, 30, 18, 50, 40, 12, 16}};
    for (const TestCase *c : p.testsOf(scope))
        t.rows << QStringList{c->id,
                              c->component,
                              c->title,
                              labelOf(verificationMethods(), c->method),
                              c->procedure,
                              c->expected,
                              labelOf(testStatuses(), c->status()),
                              c->requirements.join(u'\n')};
    return t;
}

Table forwardMatrix(const Project &p, const QString &scope)
{
    Table t{QStringLiteral("Traceability matrix"),
            {"Requirement", "Component", "Title", "Derived requirements", "Tests"},
            {},
            {14, 12, 34, 44, 44}};
    const auto derived = p.derivedIndex(), tests = p.testIndex();
    const auto reqLabels = requirementLabels(p), tstLabels = testLabels(p);
    for (const Requirement *r : p.requirementsOf(scope))
        t.rows << QStringList{r->id, r->component, r->title, join(derived.value(r->id), reqLabels),
                              join(tests.value(r->id), tstLabels)};
    return t;
}

Table reverseMatrix(const Project &p, const QString &scope)
{
    Table t{QStringLiteral("Reverse traceability matrix"),
            {"Requirement", "Component", "Title", "Traces to", "Source"},
            {},
            {14, 12, 34, 44, 30}};
    const auto labels = requirementLabels(p);
    for (const Requirement *r : p.requirementsOf(scope))
        t.rows << QStringList{r->id, r->component, r->title, join(r->parents, labels), r->source};
    return t;
}

Table testReverseMatrix(const Project &p, const QString &scope)
{
    Table t{QStringLiteral("Tests to requirements"),
            {"Test", "Component", "Title", "Status", "Verified requirements"},
            {},
            {14, 12, 34, 12, 50}};
    const auto labels = requirementLabels(p);
    for (const TestCase *c : p.testsOf(scope))
        t.rows << QStringList{c->id, c->component, c->title, labelOf(testStatuses(), c->status()),
                              join(c->requirements, labels)};
    return t;
}

Table derivedGrid(const Project &p, const QString &scope)
{
    return grid(p, scope, QStringLiteral("Requirements x derived"), p.derivedIndex());
}

Table testGrid(const Project &p, const QString &scope)
{
    return grid(p, scope, QStringLiteral("Requirements x tests"), p.testIndex());
}

QString RequirementVerification::stateText() const
{
    switch (state) {
    case NoTests: return QStringLiteral("No tests");
    case Incomplete: return QStringLiteral("Not verified");
    case Failed: return QStringLiteral("Failed");
    case Verified: break;
    }
    return QStringLiteral("Verified");
}

QString RequirementVerification::text() const
{
    if (state != Verified)
        return stateText();
    return when.isEmpty() ? QStringLiteral("Verified, date not recorded") : QStringLiteral("Verified ") + when;
}

QHash<QString, RequirementVerification> verificationIndex(const Project &p)
{
    QHash<QString, QVector<const TestCase *>> tests;
    for (const TestCase &t : p.tests)
        for (const QString &id : t.requirements)
            tests[id] << &t;
    QHash<QString, RequirementVerification> out;
    for (auto it = tests.begin(); it != tests.end(); ++it) {
        RequirementVerification &v = out[it.key()];
        v.state = RequirementVerification::Verified;
        QVector<TestRun> latest;
        for (const TestCase *t : it.value()) {
            if (t->status() == QLatin1String("failed"))
                v.state = RequirementVerification::Failed;
            else if (t->status() != QLatin1String("passed") && v.state != RequirementVerification::Failed)
                v.state = RequirementVerification::Incomplete;
            if (!t->runs.isEmpty())
                latest << t->runs.last();
        }
        if (v.state != RequirementVerification::Verified)
            continue;
        std::sort(latest.begin(), latest.end(), runBefore);
        if (latest.first().time().isValid()) // undated results sort first
            v.when = latest.last().whenText();
    }
    return out;
}

VerificationSummary verificationSummary(const Project &p, const QString &scope)
{
    const auto index = verificationIndex(p);
    VerificationSummary s;
    for (const Requirement &r : p.requirements) {
        if (!scope.isEmpty() && r.component != scope)
            continue;
        const auto state = index.value(r.id).state;
        ++s.requirements;
        s.verified += state == RequirementVerification::Verified;
        s.failed += state == RequirementVerification::Failed;
    }
    return s;
}

QVector<Finding> checkProject(const Project &p, const QString &scope)
{
    static const QRegularExpression shall(QStringLiteral("\\bshall\\b"), QRegularExpression::CaseInsensitiveOption);
    QVector<Finding> out;
    const auto derived = p.derivedIndex(), tests = p.testIndex();
    for (const Requirement *r : p.requirementsOf(scope)) {
        if (r->text.trimmed().isEmpty())
            out.append({r->id, QStringLiteral("The requirement has no text.")});
        else if (!shall.match(r->text).hasMatch())
            out.append({r->id, QStringLiteral("The text does not contain \"shall\".")});
        if (r->verification.isEmpty())
            out.append({r->id, QStringLiteral("No verification method is assigned.")});
        if (!isTopLevel(p, *r) && r->parents.isEmpty())
            out.append({r->id, QStringLiteral("Not traced to a higher-level requirement.")});
        if (!p.childComponents(r->component).isEmpty() && !derived.contains(r->id))
            out.append({r->id, QStringLiteral("No lower-level requirement is derived from it.")});
        if (r->verification.contains(QStringLiteral("test")) && !tests.contains(r->id))
            out.append({r->id, QStringLiteral("Verified by test, but no test is linked.")});
    }
    for (const TestCase *t : p.testsOf(scope)) {
        if (t->requirements.isEmpty())
            out.append({t->id, QStringLiteral("The test does not verify any requirement.")});
        if (t->runs.isEmpty())
            continue;
        if (t->runs.last().when.isEmpty() || t->runs.last().tester.isEmpty())
            out.append({t->id, QStringLiteral("The latest result does not say when or by whom the test was performed.")});
        if (t->status() != QLatin1String("passed"))
            out.append({t->id, QStringLiteral("The latest result is \"%1\".").arg(labelOf(testStatuses(), t->status()))});
    }
    return out;
}

} // namespace rm
