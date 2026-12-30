#include "Project.h"
#include "Standard.h"

#include <QDate>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <algorithm>

namespace rm {

namespace {

constexpr int kFormatVersion = 2; // 2: test results are records with date and tester
const auto kFormat = QStringLiteral("ReqMaker");
const auto kTestPrefix = QStringLiteral("TST");

template <class T, class F>
auto *findBy(T &items, F match)
{
    const auto it = std::find_if(items.begin(), items.end(), match);
    return it == items.end() ? nullptr : &*it;
}

bool same(const QString &a, const QString &b)
{
    return a.compare(b, Qt::CaseInsensitive) == 0;
}

template <class T>
QVector<const T *> sortedOf(const QVector<T> &items, const QString &component)
{
    QVector<const T *> out;
    for (const T &item : items)
        if (component.isEmpty() || item.component == component)
            out << &item;
    std::sort(out.begin(), out.end(), [](const T *a, const T *b) { return idLess(a->id, b->id); });
    return out;
}

QStringList toStringList(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &e : v.toArray())
        if (e.isString() && !out.contains(e.toString()))
            out << e.toString();
    return out;
}

QString validKey(const Choices &choices, const QString &key, const QString &fallback, const QString &where,
                 QStringList &warnings)
{
    if (hasKey(choices, key))
        return key;
    if (!key.isEmpty())
        warnings << QStringLiteral("%1: unknown value \"%2\" replaced with \"%3\".").arg(where, key, fallback);
    return fallback;
}

} // namespace

bool idLess(const QString &a, const QString &b)
{
    int i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].isDigit() && b[j].isDigit()) {
            int i2 = i, j2 = j;
            while (i2 < a.size() && a[i2].isDigit())
                ++i2;
            while (j2 < b.size() && b[j2].isDigit())
                ++j2;
            while (i < i2 - 1 && a[i] == u'0')
                ++i;
            while (j < j2 - 1 && b[j] == u'0')
                ++j;
            if (i2 - i != j2 - j)
                return i2 - i < j2 - j;
            for (; i < i2; ++i, ++j)
                if (a[i] != b[j])
                    return a[i] < b[j];
        } else {
            const QChar x = a[i].toLower(), y = b[j].toLower();
            if (x != y)
                return x < y;
            ++i;
            ++j;
        }
    }
    if (a.size() - i != b.size() - j)
        return a.size() - i < b.size() - j;
    return a < b;
}

void TestRun::setTime(const QDateTime &t)
{
    when = t.toOffsetFromUtc(t.offsetFromUtc()).toString(Qt::ISODate);
}

QString TestRun::whenText(bool withZone) const
{
    const QDateTime t = time();
    if (!t.isValid())
        return {};
    const QString text = t.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    if (!withZone || t.timeSpec() == Qt::LocalTime) // no offset was written in the file
        return text;
    const int minutes = t.offsetFromUtc() / 60;
    return text + QStringLiteral(" (UTC%1%2:%3)")
                      .arg(minutes < 0 ? QLatin1Char('-') : QLatin1Char('+'))
                      .arg(qAbs(minutes) / 60, 2, 10, QLatin1Char('0'))
                      .arg(qAbs(minutes) % 60, 2, 10, QLatin1Char('0'));
}

bool runBefore(const TestRun &a, const TestRun &b)
{
    const QDateTime x = a.time(), y = b.time();
    if (x.isValid() != y.isValid())
        return !x.isValid();
    return x.isValid() && x < y;
}

void TestCase::addRun(const TestRun &run)
{
    runs.insert(std::upper_bound(runs.begin(), runs.end(), run, runBefore), run);
}

Project Project::createNew(const QString &name, const QString &systemCode, const QString &systemName)
{
    Project p;
    p.info.name = name;
    p.info.date = QDate::currentDate().toString(Qt::ISODate);
    Component system;
    system.code = systemCode;
    system.name = systemName;
    system.kind = QStringLiteral("system");
    p.components << system;
    return p;
}

Component *Project::component(const QString &code)
{
    return findBy(components, [&](const Component &c) { return c.code == code; });
}
const Component *Project::component(const QString &code) const
{
    return findBy(components, [&](const Component &c) { return c.code == code; });
}
Requirement *Project::requirement(const QString &id)
{
    return findBy(requirements, [&](const Requirement &r) { return r.id == id; });
}
const Requirement *Project::requirement(const QString &id) const
{
    return findBy(requirements, [&](const Requirement &r) { return r.id == id; });
}
TestCase *Project::test(const QString &id)
{
    return findBy(tests, [&](const TestCase &t) { return t.id == id; });
}
const TestCase *Project::test(const QString &id) const
{
    return findBy(tests, [&](const TestCase &t) { return t.id == id; });
}

bool Project::isValidIdentifier(const QString &id)
{
    static const QRegularExpression re(QStringLiteral("\\A[A-Za-z0-9][A-Za-z0-9._/\\-]{0,63}\\z"));
    return re.match(id).hasMatch();
}

bool Project::isIdFree(const QString &id) const
{
    return !findBy(requirements, [&](const Requirement &r) { return same(r.id, id); })
        && !findBy(tests, [&](const TestCase &t) { return same(t.id, id); });
}

bool Project::isCodeFree(const QString &code) const
{
    return !findBy(components, [&](const Component &c) { return same(c.code, code); });
}

QString Project::takeNextId(const QString &prefix)
{
    int &last = m_counters[prefix.toUpper()];
    QString id;
    do {
        id = QStringLiteral("%1-%2").arg(prefix).arg(++last, 4, 10, QLatin1Char('0'));
    } while (!isIdFree(id));
    return id;
}

QString Project::addRequirement(const QString &componentCode)
{
    if (!component(componentCode))
        return {};
    Requirement r;
    r.id = takeNextId(componentCode);
    r.component = componentCode;
    requirements << r;
    return r.id;
}

QString Project::duplicateRequirement(const QString &id)
{
    const Requirement *source = requirement(id);
    if (!source)
        return {};
    Requirement copy = *source;
    copy.id = takeNextId(copy.component);
    copy.status = QStringLiteral("draft");
    requirements << copy;
    return copy.id;
}

QString Project::addTest(const QString &componentCode)
{
    if (!component(componentCode))
        return {};
    TestCase t;
    t.id = takeNextId(kTestPrefix);
    t.component = componentCode;
    tests << t;
    return t.id;
}

void Project::removeRequirement(const QString &idRef)
{
    const QString id = idRef; // the argument may live inside the removed item
    requirements.removeIf([&](const Requirement &r) { return r.id == id; });
    for (Requirement &r : requirements)
        r.parents.removeAll(id);
    for (TestCase &t : tests)
        t.requirements.removeAll(id);
}

void Project::removeTest(const QString &idRef)
{
    const QString id = idRef;
    tests.removeIf([&](const TestCase &t) { return t.id == id; });
}

void Project::removeComponent(const QString &code)
{
    const QStringList doomed = componentSubtree(code);
    QSet<QString> gone;
    for (const Requirement &r : std::as_const(requirements))
        if (doomed.contains(r.component))
            gone << r.id;
    requirements.removeIf([&](const Requirement &r) { return gone.contains(r.id); });
    tests.removeIf([&](const TestCase &t) { return doomed.contains(t.component); });
    components.removeIf([&](const Component &c) { return doomed.contains(c.code); });
    const auto isGone = [&](const QString &id) { return gone.contains(id); };
    for (Requirement &r : requirements)
        r.parents.removeIf(isGone);
    for (TestCase &t : tests)
        t.requirements.removeIf(isGone);
}

bool Project::renameRequirement(const QString &fromRef, const QString &to)
{
    const QString from = fromRef;
    Requirement *target = requirement(from);
    if (!target || !isValidIdentifier(to) || (!same(from, to) && !isIdFree(to)))
        return false;
    target->id = to;
    for (Requirement &r : requirements)
        for (QString &id : r.parents)
            if (id == from)
                id = to;
    for (TestCase &t : tests)
        for (QString &id : t.requirements)
            if (id == from)
                id = to;
    return true;
}

bool Project::renameTest(const QString &from, const QString &to)
{
    TestCase *target = test(from);
    if (!target || !isValidIdentifier(to) || (!same(from, to) && !isIdFree(to)))
        return false;
    target->id = to;
    return true;
}

bool Project::renameComponent(const QString &fromRef, const QString &to)
{
    const QString from = fromRef;
    Component *target = component(from);
    if (!target || !isValidIdentifier(to) || (!same(from, to) && !isCodeFree(to)))
        return false;
    target->code = to;
    for (Component &c : components)
        if (c.parent == from)
            c.parent = to;
    for (Requirement &r : requirements)
        if (r.component == from)
            r.component = to;
    for (TestCase &t : tests)
        if (t.component == from)
            t.component = to;
    return true;
}

QStringList Project::childComponents(const QString &code) const
{
    QStringList out;
    for (const Component &c : components)
        if (c.parent == code)
            out << c.code;
    return out;
}

QStringList Project::componentSubtree(const QString &code) const
{
    QStringList out{code};
    for (int i = 0; i < out.size(); ++i)
        out << childComponents(QString(out[i]));
    return out;
}

QVector<const Requirement *> Project::requirementsOf(const QString &c) const
{
    return sortedOf(requirements, c);
}

QVector<const TestCase *> Project::testsOf(const QString &c) const
{
    return sortedOf(tests, c);
}

QMap<QString, QStringList> Project::derivedIndex() const
{
    QMap<QString, QStringList> index;
    for (const Requirement *r : requirementsOf({}))
        for (const QString &parent : r->parents)
            index[parent] << r->id;
    return index;
}

QMap<QString, QStringList> Project::testIndex() const
{
    QMap<QString, QStringList> index;
    for (const TestCase *t : testsOf({}))
        for (const QString &req : t->requirements)
            index[req] << t->id;
    return index;
}

QStringList Project::derivedClosure(const QString &id) const
{
    const auto index = derivedIndex();
    QStringList out;
    QSet<QString> seen{id};
    QStringList queue{id};
    while (!queue.isEmpty()) {
        for (const QString &child : index.value(queue.takeFirst())) {
            if (seen.contains(child))
                continue;
            seen << child;
            out << child;
            queue << child;
        }
    }
    return out;
}

QString Project::firstDifference(const Project &other) const
{
    const QJsonObject mine = toJson(), theirs = other.toJson();
    QString changed;
    for (const auto &list : {QStringLiteral("requirements"), QStringLiteral("tests")}) {
        QHash<QString, QJsonObject> known;
        for (const QJsonValue &v : theirs[list].toArray())
            known[v[QLatin1String("id")].toString()] = v.toObject();
        for (const QJsonValue &v : mine[list].toArray()) {
            const QString id = v[QLatin1String("id")].toString();
            if (!known.contains(id))
                return id; // new items first: a renamed one also changes those linked to it
            if (changed.isEmpty() && known[id] != v.toObject())
                changed = id;
        }
    }
    return changed;
}

void Project::keepCountersOf(const Project &later)
{
    for (auto it = later.m_counters.begin(); it != later.m_counters.end(); ++it)
        m_counters[it.key()] = std::max(m_counters.value(it.key()), it.value());
}

QJsonObject Project::toJson() const
{
    QJsonObject root;
    root["header"] = QJsonObject{{"format", kFormat},
                                 {"formatVersion", kFormatVersion},
                                 {"generator", QStringLiteral("ReqMaker " REQMAKER_VERSION)}};
    root["project"] = QJsonObject{{"name", info.name},
                                  {"documentNumber", info.documentNumber},
                                  {"version", info.version},
                                  {"date", info.date},
                                  {"contractNumber", info.contractNumber},
                                  {"cdrlItem", info.cdrlItem},
                                  {"preparedFor", info.preparedFor},
                                  {"preparedBy", info.preparedBy},
                                  {"classification", info.classification},
                                  {"distribution", info.distribution}};
    QJsonArray comps, reqs, tsts;
    for (const Component &c : components) {
        QJsonObject sections;
        for (auto it = c.sections.begin(); it != c.sections.end(); ++it)
            if (!it.value().trimmed().isEmpty())
                sections[it.key()] = it.value();
        comps << QJsonObject{{"code", c.code},     {"name", c.name},
                             {"kind", c.kind},     {"parent", c.parent},
                             {"description", c.description}, {"sections", sections}};
    }
    for (const Requirement &r : requirements)
        reqs << QJsonObject{{"id", r.id},
                            {"component", r.component},
                            {"title", r.title},
                            {"text", r.text},
                            {"type", r.type},
                            {"group", r.group},
                            {"verification", QJsonArray::fromStringList(r.verification)},
                            {"criticality", r.criticality},
                            {"status", r.status},
                            {"rationale", r.rationale},
                            {"source", r.source},
                            {"parents", QJsonArray::fromStringList(r.parents)}};
    for (const TestCase &t : tests) {
        QJsonArray runs;
        for (const TestRun &r : t.runs)
            runs << QJsonObject{{"result", r.result}, {"when", r.when},       {"tester", r.tester},
                                {"witness", r.witness}, {"itemVersion", r.itemVersion}, {"actual", r.actual}};
        tsts << QJsonObject{{"id", t.id},
                            {"component", t.component},
                            {"title", t.title},
                            {"method", t.method},
                            {"procedure", t.procedure},
                            {"expected", t.expected},
                            {"requirements", QJsonArray::fromStringList(t.requirements)},
                            {"runs", runs}};
    }
    QJsonObject counters;
    for (auto it = m_counters.begin(); it != m_counters.end(); ++it)
        counters[it.key()] = it.value();
    root["components"] = comps;
    root["requirements"] = reqs;
    root["tests"] = tsts;
    root["counters"] = counters;
    return root;
}

bool Project::fromJson(const QJsonObject &root, Project &out, QString &error, QStringList &warnings)
{
    // The first files had these values directly in the root object.
    const QJsonObject header = root.contains("header") ? root["header"].toObject() : root;
    if (header["format"].toString() != kFormat) {
        error = QStringLiteral("This is not a ReqMaker project file.");
        return false;
    }
    if (header["formatVersion"].toInt() > kFormatVersion) {
        error = QStringLiteral("This project was saved by a newer version of ReqMaker.");
        return false;
    }

    Project p;
    const QJsonObject info = root["project"].toObject();
    p.info.name = info["name"].toString();
    p.info.documentNumber = info["documentNumber"].toString();
    p.info.version = info["version"].toString();
    p.info.date = info["date"].toString();
    p.info.contractNumber = info["contractNumber"].toString();
    p.info.cdrlItem = info["cdrlItem"].toString();
    p.info.preparedFor = info["preparedFor"].toString();
    p.info.preparedBy = info["preparedBy"].toString();
    p.info.classification = info["classification"].toString();
    p.info.distribution = info["distribution"].toString();

    // Components: exactly one root, no duplicates, no cycles.
    int roots = 0;
    QSet<QString> codes;
    for (const QJsonValue &v : root["components"].toArray()) {
        const QJsonObject o = v.toObject();
        Component c;
        c.code = o["code"].toString();
        if (!isValidIdentifier(c.code) || codes.contains(c.code.toUpper())) {
            error = QStringLiteral("Invalid or duplicate component code \"%1\".").arg(c.code);
            return false;
        }
        codes << c.code.toUpper();
        c.name = o["name"].toString();
        c.parent = o["parent"].toString();
        c.kind = validKey(componentKinds(), o["kind"].toString(), QStringLiteral("subsystem"), c.code, warnings);
        c.description = o["description"].toString();
        const QJsonObject sections = o["sections"].toObject();
        for (auto it = sections.begin(); it != sections.end(); ++it)
            c.sections[it.key()] = it.value().toString();
        if (c.parent.isEmpty()) {
            ++roots;
            c.kind = QStringLiteral("system");
        }
        p.components << c;
    }
    if (roots != 1) {
        error = QStringLiteral("The project must contain exactly one top-level system; found %1.").arg(roots);
        return false;
    }
    for (const Component &c : std::as_const(p.components)) {
        if (!c.parent.isEmpty()) {
            const Component *parent = p.component(c.parent);
            if (!parent || !parent->canHaveChildren()) {
                error = QStringLiteral("Component \"%1\" has an invalid parent \"%2\".").arg(c.code, c.parent);
                return false;
            }
        } else if (p.componentSubtree(c.code).size() != p.components.size()) {
            error = QStringLiteral("The component hierarchy contains a cycle.");
            return false;
        }
    }

    QSet<QString> ids; // upper case, requirements and tests together
    const auto claimId = [&](const QString &id) {
        if (!isValidIdentifier(id) || ids.contains(id.toUpper())) {
            error = QStringLiteral("Invalid or duplicate identifier \"%1\".").arg(id);
            return false;
        }
        ids << id.toUpper();
        return true;
    };
    const auto checkComponent = [&](const QString &id, const QString &code) {
        if (p.component(code))
            return true;
        error = QStringLiteral("%1 belongs to an unknown component \"%2\".").arg(id, code);
        return false;
    };

    QSet<QString> reqIds;
    for (const QJsonValue &v : root["requirements"].toArray()) {
        const QJsonObject o = v.toObject();
        Requirement r;
        r.id = o["id"].toString();
        r.component = o["component"].toString();
        if (!claimId(r.id) || !checkComponent(r.id, r.component))
            return false;
        r.title = o["title"].toString();
        r.text = o["text"].toString();
        r.type = validKey(requirementTypes(), o["type"].toString(), QStringLiteral("other"), r.id, warnings);
        r.group = o["group"].toString();
        for (const QString &m : toStringList(o["verification"])) {
            if (hasKey(verificationMethods(), m))
                r.verification << m;
            else
                warnings << QStringLiteral("%1: unknown verification method \"%2\" dropped.").arg(r.id, m);
        }
        r.criticality = validKey(criticalities(), o["criticality"].toString(), r.criticality, r.id, warnings);
        r.status = validKey(requirementStatuses(), o["status"].toString(), r.status, r.id, warnings);
        r.rationale = o["rationale"].toString();
        r.source = o["source"].toString();
        r.parents = toStringList(o["parents"]);
        reqIds << r.id;
        p.requirements << r;
    }
    for (const QJsonValue &v : root["tests"].toArray()) {
        const QJsonObject o = v.toObject();
        TestCase t;
        t.id = o["id"].toString();
        t.component = o["component"].toString();
        if (!claimId(t.id) || !checkComponent(t.id, t.component))
            return false;
        t.title = o["title"].toString();
        t.method = validKey(verificationMethods(), o["method"].toString(), t.method, t.id, warnings);
        t.procedure = o["procedure"].toString();
        t.expected = o["expected"].toString();
        const auto isResult = [](const QString &key) {
            return key != QLatin1String("notrun") && hasKey(testStatuses(), key);
        };
        for (const QJsonValue &e : o["runs"].toArray()) {
            const QJsonObject x = e.toObject();
            TestRun r{x["result"].toString(), x["when"].toString(), x["tester"].toString(),
                      x["witness"].toString(), x["itemVersion"].toString(), x["actual"].toString()};
            if (!isResult(r.result)) {
                warnings << QStringLiteral("%1: a result with the unknown value \"%2\" was dropped.").arg(t.id, r.result);
                continue;
            }
            if (!r.when.isEmpty() && !r.time().isValid()) {
                warnings << QStringLiteral("%1: the invalid date \"%2\" of a result was removed.").arg(t.id, r.when);
                r.when.clear();
            }
            t.addRun(r);
        }
        // Version 1 stored only a status. Keep it, without inventing when or by whom.
        if (t.runs.isEmpty() && isResult(o["status"].toString()))
            t.addRun({o["status"].toString(), {}, {}, {}, {}, QStringLiteral("Recorded before ReqMaker kept dates and names.")});
        t.requirements = toStringList(o["requirements"]);
        p.tests << t;
    }

    // Links must point to existing requirements and must not form cycles.
    const auto dropDangling = [&](const QString &owner, QStringList &links) {
        links.removeIf([&](const QString &target) {
            if (reqIds.contains(target) && target != owner)
                return false;
            warnings << QStringLiteral("%1: invalid link to \"%2\" dropped.").arg(owner, target);
            return true;
        });
    };
    for (Requirement &r : p.requirements)
        dropDangling(r.id, r.parents);
    for (TestCase &t : p.tests)
        dropDangling(t.id, t.requirements);
    // Repeatedly strip requirements whose parents are all resolved; what is left is on, or below, a cycle.
    QHash<QString, int> open;
    QStringList ready;
    const auto derived = p.derivedIndex();
    for (const Requirement &r : std::as_const(p.requirements)) {
        open[r.id] = r.parents.size();
        if (r.parents.isEmpty())
            ready << r.id;
    }
    while (!ready.isEmpty()) {
        const QString id = ready.takeLast();
        open.remove(id);
        for (const QString &child : derived.value(id))
            if (--open[child] == 0)
                ready << child;
    }
    if (!open.isEmpty()) {
        error = QStringLiteral("The trace links form a cycle involving: %1.")
                    .arg(QStringList(open.keys()).mid(0, 5).join(QStringLiteral(", ")));
        return false;
    }

    // Counters, corrected against the identifiers that are actually present.
    const QJsonObject counters = root["counters"].toObject();
    for (auto it = counters.begin(); it != counters.end(); ++it)
        p.m_counters[it.key().toUpper()] = std::max(0, it.value().toInt());
    static const QRegularExpression numbered(QStringLiteral("\\A(.+)-(\\d{1,9})\\z"));
    for (const QString &id : std::as_const(ids)) {
        const auto m = numbered.match(id);
        if (m.hasMatch()) {
            int &last = p.m_counters[m.captured(1)];
            last = std::max(last, m.captured(2).toInt());
        }
    }
    out = p;
    return true;
}

QByteArray Project::toFile() const
{
    // Qt sorts the keys of an object. The header has to come first, so that the first bytes of the file
    // identify it; it is written on its own and joined with the rest.
    QJsonObject rest = toJson();
    const QJsonObject header{{"header", rest.take("header")}};
    QByteArray text = QJsonDocument(header).toJson(QJsonDocument::Indented);
    text.truncate(text.lastIndexOf('}'));
    return text.trimmed() + ',' + QJsonDocument(rest).toJson(QJsonDocument::Indented).mid(1);
}

bool Project::save(const QString &path, QString &error) const
{
    QSaveFile file(path); // atomic: a failed save never damages the existing file
    const QByteArray data = toFile();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}

bool Project::load(const QString &path, Project &out, QString &error, QStringList &warnings)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    QJsonParseError parse;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError) {
        error = QStringLiteral("Invalid JSON at byte %1: %2").arg(parse.offset).arg(parse.errorString());
        return false;
    }
    return fromJson(doc.object(), out, error, warnings);
}

} // namespace rm
