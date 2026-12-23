// Definitions taken from MIL-STD-498: document outlines and enumerations.
#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

namespace rm {

struct Choice {
    QString key;   // stored in the project file
    QString label; // shown to the user
};
using Choices = QVector<Choice>;

const Choices &componentKinds();
const Choices &verificationMethods();
const Choices &criticalities();
const Choices &requirementStatuses();
const Choices &testStatuses();

QString labelOf(const Choices &choices, const QString &key);
QString labelsOf(const Choices &choices, const QStringList &keys, const QString &sep = QStringLiteral(", "));
bool hasKey(const Choices &choices, const QString &key);

enum class SpecKind { Sss, Srs };
SpecKind specKindFor(const QString &componentKind);
QString specName(SpecKind kind);      // "SSS" / "SRS"
QString specLongName(SpecKind kind);
QString specDid(SpecKind kind);       // Data Item Description number

enum class SectionRole {
    Container,           // heading only
    Text,                // free text written by the user
    Requirements,        // requirements of the type with the same key
    GroupedRequirements, // same, with one sub-paragraph per capability/interface
    Precedence,
    Qualification,
    Traceability
};

struct Section {
    QString key;
    int level; // 1..3
    QString number;
    QString sssTitle;
    QString srsTitle;
    SectionRole role;
    QString guidance;

    QString title(SpecKind k) const { return k == SpecKind::Sss ? sssTitle : srsTitle; }
    bool holdsRequirements() const
    {
        return role == SectionRole::Requirements || role == SectionRole::GroupedRequirements;
    }
};

// The SSS (DI-IPSC-81431) and SRS (DI-IPSC-81433) share one numbering scheme.
const QVector<Section> &specSections();
const Section *findSection(const QString &key);

// Requirement types are the paragraphs of section 3 that hold requirements.
const Choices &requirementTypes();
bool typeIsGrouped(const QString &typeKey);

} // namespace rm
