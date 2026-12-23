#include "Standard.h"

namespace rm {

const Choices &componentKinds()
{
    static const Choices c{{"system", "System"},
                           {"subsystem", "Subsystem"},
                           {"hwci", "HWCI (hardware item)"},
                           {"csci", "CSCI (software item)"}};
    return c;
}

const Choices &verificationMethods()
{
    static const Choices c{{"demonstration", "Demonstration"},
                           {"test", "Test"},
                           {"analysis", "Analysis"},
                           {"inspection", "Inspection"},
                           {"special", "Special qualification method"}};
    return c;
}

const Choices &criticalities()
{
    static const Choices c{{"critical", "Critical"}, {"high", "High"}, {"medium", "Medium"}, {"low", "Low"}};
    return c;
}

const Choices &requirementStatuses()
{
    static const Choices c{{"draft", "Draft"}, {"reviewed", "Reviewed"}, {"approved", "Approved"}};
    return c;
}

const Choices &testStatuses()
{
    static const Choices c{{"notrun", "Not run"}, {"passed", "Passed"}, {"failed", "Failed"}, {"blocked", "Blocked"}};
    return c;
}

QString labelOf(const Choices &choices, const QString &key)
{
    for (const Choice &c : choices)
        if (c.key == key)
            return c.label;
    return key;
}

QString labelsOf(const Choices &choices, const QStringList &keys, const QString &sep)
{
    QStringList out;
    for (const Choice &c : choices) // keeps the standard order
        if (keys.contains(c.key))
            out << c.label;
    return out.join(sep);
}

bool hasKey(const Choices &choices, const QString &key)
{
    for (const Choice &c : choices)
        if (c.key == key)
            return true;
    return false;
}

SpecKind specKindFor(const QString &componentKind)
{
    return componentKind == QLatin1String("csci") ? SpecKind::Srs : SpecKind::Sss;
}

QString specName(SpecKind k)
{
    return k == SpecKind::Sss ? QStringLiteral("SSS") : QStringLiteral("SRS");
}

QString specLongName(SpecKind k)
{
    return k == SpecKind::Sss ? QStringLiteral("System/Subsystem Specification")
                              : QStringLiteral("Software Requirements Specification");
}

QString specDid(SpecKind k)
{
    return k == SpecKind::Sss ? QStringLiteral("DI-IPSC-81431") : QStringLiteral("DI-IPSC-81433");
}

const QVector<Section> &specSections()
{
    using R = SectionRole;
    static const QVector<Section> s{
        {"scope", 1, "1", "Scope", "Scope", R::Container, ""},
        {"identification", 2, "1.1", "Identification", "Identification", R::Text,
         "Give the full identification of the item this document applies to: identification number, title, "
         "abbreviation, version and release number."},
        {"overview", 2, "1.2", "System overview", "System overview", R::Text,
         "State the purpose of the system and the item, its general nature, the history of its development, "
         "operation and maintenance, the sponsor, acquirer, user, developer and support agencies, and the "
         "operating sites."},
        {"documentOverview", 2, "1.3", "Document overview", "Document overview", R::Text,
         "Summarize the purpose and contents of this document and any security or privacy considerations "
         "associated with its use."},
        {"referenced", 1, "2", "Referenced documents", "Referenced documents", R::Text,
         "List number, title, revision and date of every document referenced here, and the source of those not "
         "available through normal channels."},
        {"requirements", 1, "3", "Requirements", "Requirements", R::Container, ""},
        {"states", 2, "3.1", "Required states and modes", "Required states and modes", R::Requirements,
         "Identify and define each required state and mode (e.g. idle, ready, active, degraded, emergency) and "
         "correlate requirements to them. If none are required, say so."},
        {"capability", 2, "3.2", "System capability requirements", "CSCI capability requirements",
         R::GroupedRequirements,
         "One sub-paragraph per capability, itemizing its requirements with measurable parameters such as response "
         "times, accuracy, capacities and behaviour under unexpected conditions."},
        {"externalInterface", 2, "3.3", "System external interface requirements",
         "CSCI external interface requirements", R::GroupedRequirements,
         "Requirements for interfaces with external entities, one sub-paragraph per interface. An Interface "
         "Requirements Specification (IRS) may be referenced instead."},
        {"internalInterface", 2, "3.4", "System internal interface requirements",
         "CSCI internal interface requirements", R::Requirements,
         "Requirements imposed on interfaces internal to the item. If all are left to the design, say so."},
        {"internalData", 2, "3.5", "System internal data requirements", "CSCI internal data requirements",
         R::Requirements,
         "Requirements imposed on data internal to the item, including databases and data files. If all are left "
         "to the design, say so."},
        {"adaptation", 2, "3.6", "Adaptation requirements", "Adaptation requirements", R::Requirements,
         "Requirements for installation-dependent data and for operational parameters that may vary with "
         "operational needs."},
        {"safety", 2, "3.7", "Safety requirements", "Safety requirements", R::Requirements,
         "Requirements for preventing or minimizing unintended hazards to personnel, property and the "
         "environment."},
        {"security", 2, "3.8", "Security and privacy requirements", "Security and privacy requirements",
         R::Requirements,
         "Security and privacy environment, type and degree of protection to be provided, safeguards, policy and "
         "accreditation criteria."},
        {"environment", 2, "3.9", "System environment requirements", "CSCI environment requirements",
         R::Requirements,
         "Requirements on the environment in which the item must operate: for a system, natural and induced "
         "conditions; for a CSCI, the computer hardware and operating system."},
        {"computerResources", 2, "3.10", "Computer resource requirements", "Computer resource requirements",
         R::Container, ""},
        {"computerHardware", 3, "3.10.1", "Computer hardware requirements", "Computer hardware requirements",
         R::Requirements,
         "Requirements on the computer hardware to be used: number, type, size, capacity of processors, memory, "
         "storage, and other equipment."},
        {"computerUtilization", 3, "3.10.2", "Computer hardware resource utilization requirements",
         "Computer hardware resource utilization requirements", R::Requirements,
         "Maximum allowable use of processor, memory, storage and communications capacity, and the conditions under "
         "which it is measured."},
        {"computerSoftware", 3, "3.10.3", "Computer software requirements", "Computer software requirements",
         R::Requirements,
         "Requirements on software that must be used by or incorporated into the item: operating systems, "
         "databases, libraries, with nomenclature and version."},
        {"computerCommunications", 3, "3.10.4", "Computer communications requirements",
         "Computer communications requirements", R::Requirements,
         "Requirements on computer communications: topology, transmission techniques, data rates, gateways, "
         "protocols and diagnostics."},
        {"quality", 2, "3.11", "System quality factors", "Software quality factors", R::Requirements,
         "Quantitative requirements on functionality, reliability, maintainability, availability, flexibility, "
         "portability, reusability, testability and usability."},
        {"design", 2, "3.12", "Design and construction constraints", "Design and implementation constraints",
         R::Requirements,
         "Requirements that constrain the design: particular architecture, standards, materials, languages, "
         "Government-furnished items, growth and expandability."},
        {"personnel", 2, "3.13", "Personnel-related requirements", "Personnel-related requirements",
         R::Requirements,
         "Number, skill levels, duty cycles and training needs of the personnel who will use or support the item; "
         "human factors engineering requirements."},
        {"training", 2, "3.14", "Training-related requirements", "Training-related requirements", R::Requirements,
         "Requirements pertaining to training, including training devices and training software."},
        {"logistics", 2, "3.15", "Logistics-related requirements", "Logistics-related requirements",
         R::Requirements,
         "Requirements for maintenance, software support, transportation, supply system, and impact on existing "
         "facilities and equipment."},
        {"other", 2, "3.16", "Other requirements", "Other requirements", R::Requirements,
         "Requirements not covered by the previous paragraphs."},
        {"packaging", 2, "3.17", "Packaging requirements", "Packaging requirements", R::Requirements,
         "Requirements for packaging, labelling and handling the item for delivery."},
        {"precedence", 2, "3.18", "Precedence and criticality of requirements",
         "Precedence and criticality of requirements", R::Precedence,
         "Specify the order of precedence, criticality or assigned weights of the requirements. The criticality "
         "table is generated from the requirement data."},
        {"qualification", 1, "4", "Qualification provisions", "Qualification provisions", R::Qualification,
         "Define the qualification methods and state which apply to each requirement. The table is generated from "
         "the verification methods of the requirements."},
        {"traceability", 1, "5", "Requirements traceability", "Requirements traceability", R::Traceability,
         "Traceability to higher-level requirements and back. The tables are generated from the trace links."},
        {"notes", 1, "6", "Notes", "Notes", R::Text,
         "General information that aids in understanding this document: background, glossary, rationale, and an "
         "alphabetical list of acronyms and abbreviations with their meanings."},
        {"appendix", 1, "A", "Appendixes", "Appendixes", R::Text,
         "Information published separately for convenience in document maintenance, such as charts or classified "
         "data. Each appendix is referenced in the main body."},
    };
    return s;
}

const Section *findSection(const QString &key)
{
    for (const Section &s : specSections())
        if (s.key == key)
            return &s;
    return nullptr;
}

const Choices &requirementTypes()
{
    static const Choices types = [] {
        Choices c;
        for (const Section &s : specSections()) {
            if (!s.holdsRequirements())
                continue;
            QString label = s.sssTitle;
            if (label.startsWith(QLatin1String("System ")))
                label = label.mid(7);
            if (label.endsWith(QLatin1String(" requirements")))
                label.chop(13);
            label[0] = label[0].toUpper();
            c.append({s.key, label + QStringLiteral(" (%1)").arg(s.number)});
        }
        return c;
    }();
    return types;
}

bool typeIsGrouped(const QString &typeKey)
{
    const Section *s = findSection(typeKey);
    return s && s->role == SectionRole::GroupedRequirements;
}

} // namespace rm
