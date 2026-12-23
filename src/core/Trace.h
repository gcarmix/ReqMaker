// Tabular views of a project, shared by the screen, Excel and Word outputs.
#pragma once
#include "Project.h"

#include <QHash>

namespace rm {

struct Table {
    QString title;
    QStringList headers;
    QVector<QStringList> rows;
    QVector<int> widths; // relative, in characters; may be shorter than headers
};

// `scope` is a component code, or empty for the whole project.
Table projectInfoTable(const Project &p);
Table requirementsTable(const Project &p, const QString &scope = {});
Table verificationTable(const Project &p, const QString &scope = {}); // latest result of every test
Table testRunsTable(const Project &p, const QString &scope = {});     // every recorded result
Table testsTable(const Project &p, const QString &scope = {});
Table forwardMatrix(const Project &p, const QString &scope = {});    // requirement -> derived requirements, tests
Table reverseMatrix(const Project &p, const QString &scope = {});    // requirement -> source requirements
Table testReverseMatrix(const Project &p, const QString &scope = {}); // test -> requirements
Table derivedGrid(const Project &p, const QString &scope = {});      // requirements x derived requirements
Table testGrid(const Project &p, const QString &scope = {});         // requirements x tests

struct RequirementVerification {
    enum State { NoTests, Incomplete, Failed, Verified } state = NoTests;
    QString when; // of the last test that completed the verification; empty if not recorded
    QString stateText() const;
    QString text() const; // state and, if verified, the date
};
QHash<QString, RequirementVerification> verificationIndex(const Project &p); // by requirement identifier

struct VerificationSummary {
    int requirements = 0;
    int verified = 0; // linked to at least one test, and every linked test passed
    int failed = 0;   // linked to at least one failed test
};
VerificationSummary verificationSummary(const Project &p, const QString &scope = {});

struct Finding {
    QString item; // requirement or test identifier
    QString message;
};
QVector<Finding> checkProject(const Project &p, const QString &scope = {});

} // namespace rm
