// Project data, integrity rules, and the JSON file format.
#pragma once
#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

namespace rm {

struct ProjectInfo {
    QString name;
    QString documentNumber; // base number printed on the title page
    QString version = QStringLiteral("1.0");
    QString date; // ISO 8601
    QString contractNumber;
    QString cdrlItem;
    QString preparedFor;
    QString preparedBy;
    QString classification;
    QString distribution;
};

struct Component {
    QString code; // unique; prefix of the generated requirement identifiers
    QString name;
    QString kind = QStringLiteral("subsystem");
    QString parent; // code of the parent, empty for the system
    QString description;
    QMap<QString, QString> sections; // specification section key -> text

    bool canHaveChildren() const { return kind == QLatin1String("system") || kind == QLatin1String("subsystem"); }
};

struct Requirement {
    QString id; // project-unique identifier
    QString component;
    QString title;
    QString text;
    QString type = QStringLiteral("capability");
    QString group; // capability or interface name, for the types that use it
    QStringList verification;
    QString criticality = QStringLiteral("medium");
    QString status = QStringLiteral("draft");
    QString rationale;
    QString source;
    QStringList parents; // higher-level requirements this one traces to
};

// One execution of a test.
struct TestRun {
    QString result; // "passed", "failed" or "blocked"
    QString when;   // ISO 8601 with the UTC offset; empty if it was not recorded
    QString tester;
    QString witness;
    QString itemVersion;
    QString actual;

    QDateTime time() const { return QDateTime::fromString(when, Qt::ISODate); }
    void setTime(const QDateTime &t);
    QString whenText(bool withZone = false) const; // in the time zone of the test
};
bool runBefore(const TestRun &a, const TestRun &b); // runs without a date come first

struct TestCase {
    QString id; // shares the identifier space of the requirements
    QString component;
    QString title;
    QString method = QStringLiteral("test");
    QString procedure;
    QString expected;
    QStringList requirements;
    QVector<TestRun> runs; // in chronological order

    QString status() const { return runs.isEmpty() ? QStringLiteral("notrun") : runs.last().result; }
    void addRun(const TestRun &run);
};

class Project {
public:
    ProjectInfo info;
    QVector<Component> components;
    QVector<Requirement> requirements;
    QVector<TestCase> tests;

    static Project createNew(const QString &name, const QString &systemCode, const QString &systemName);

    Component *component(const QString &code);
    const Component *component(const QString &code) const;
    Requirement *requirement(const QString &id);
    const Requirement *requirement(const QString &id) const;
    TestCase *test(const QString &id);
    const TestCase *test(const QString &id) const;

    // Identifiers
    static bool isValidIdentifier(const QString &id);
    bool isIdFree(const QString &id) const;        // requirements and tests
    bool isCodeFree(const QString &code) const;    // components
    QString takeNextId(const QString &prefix);     // never returns a number twice

    // Creation and removal; every link to a removed item is removed too.
    QString addRequirement(const QString &componentCode);
    QString duplicateRequirement(const QString &id);
    QString addTest(const QString &componentCode);
    void removeRequirement(const QString &id);
    void removeTest(const QString &id);
    void removeComponent(const QString &code); // with its descendants and their contents

    // Renaming follows every reference. Returns false if the name is invalid or taken.
    bool renameRequirement(const QString &from, const QString &to);
    bool renameTest(const QString &from, const QString &to);
    bool renameComponent(const QString &from, const QString &to);

    // Structure
    QStringList childComponents(const QString &code) const;
    QStringList componentSubtree(const QString &code) const; // code itself first
    QVector<const Requirement *> requirementsOf(const QString &componentCode) const; // empty code: all; sorted by id
    QVector<const TestCase *> testsOf(const QString &componentCode) const;

    // Traceability
    QMap<QString, QStringList> derivedIndex() const; // requirement -> requirements that trace to it
    QMap<QString, QStringList> testIndex() const;    // requirement -> tests that verify it
    QStringList derivedClosure(const QString &id) const; // everything below id; these cannot be its parents

    // The first requirement or test that is new or different here compared with `other`; empty if none.
    QString firstDifference(const Project &other) const;
    // Going back to an earlier state must not make identifiers given since then available again.
    void keepCountersOf(const Project &later);

    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json, Project &out, QString &error, QStringList &warnings);
    QByteArray toFile() const; // the JSON text, starting with the header
    bool save(const QString &path, QString &error) const;
    static bool load(const QString &path, Project &out, QString &error, QStringList &warnings);

private:
    QMap<QString, int> m_counters; // prefix -> last number given
};

bool idLess(const QString &a, const QString &b); // natural order: REQ-9 < REQ-10

} // namespace rm
