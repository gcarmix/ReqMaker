#include "SpecExport.h"
#include "DocxBuilder.h"
#include "Standard.h"

#include <QSet>
#include <algorithm>

namespace rm {

namespace {

class SpecWriter {
public:
    SpecWriter(const Project &p, const Component &c, const SpecOptions &o)
        : m_p(p), m_c(c), m_o(o), m_kind(specKindFor(c.kind)), m_reqs(p.requirementsOf(c.code))
    {
    }

    bool write(const QString &path, QString &error)
    {
        writeCover(m_doc, m_p, m_c, specLongName(m_kind), specName(m_kind));
        for (const Section &s : specSections())
            section(s);
        return m_doc.save(path, error);
    }

private:
    void section(const Section &s)
    {
        const QString text = m_c.sections.value(s.key).trimmed();
        if (s.key == QLatin1String("appendix"))
            m_doc.appendixHeading(s.number, s.title(m_kind));
        else
            m_doc.heading(s.level, s.title(m_kind));

        switch (s.role) {
        case SectionRole::Container:
            return;
        case SectionRole::Text:
            if (!text.isEmpty()) {
                m_doc.paragraph(text);
            } else {
                const QString fallback = defaultSectionText(m_p, m_c, s.key);
                m_doc.paragraph(fallback);
                if (fallback.isEmpty() && !guidance(s))
                    m_doc.paragraph(QStringLiteral("This section contains no information."));
            }
            return;
        case SectionRole::Requirements:
        case SectionRole::GroupedRequirements:
            requirementSection(s, text);
            return;
        case SectionRole::Precedence:
            m_doc.paragraph(text.isEmpty() ? defaultSectionText(m_p, m_c, s.key) : text);
            precedence();
            return;
        case SectionRole::Qualification:
            m_doc.paragraph(text.isEmpty() ? defaultSectionText(m_p, m_c, s.key) : text);
            qualification();
            return;
        case SectionRole::Traceability:
            m_doc.paragraph(text);
            traceability();
            return;
        }
    }

    bool guidance(const Section &s)
    {
        if (m_o.guidance)
            m_doc.paragraph(QStringLiteral("[To be completed. %1]").arg(s.guidance), QStringLiteral("Guidance"));
        return m_o.guidance;
    }

    void requirementSection(const Section &s, const QString &text)
    {
        QVector<const Requirement *> reqs;
        for (const Requirement *r : m_reqs)
            if (r->type == s.key)
                reqs << r;
        m_doc.paragraph(text);
        if (reqs.isEmpty()) {
            if (text.isEmpty() && !guidance(s))
                m_doc.paragraph(QStringLiteral("There are no requirements of this kind."));
            return;
        }
        if (s.role == SectionRole::Requirements) {
            for (const Requirement *r : std::as_const(reqs))
                requirement(*r);
            return;
        }

        const auto unnamed = QStringLiteral("General");
        QStringList groups;
        for (const Requirement *r : std::as_const(reqs)) {
            const QString g = r->group.trimmed().isEmpty() ? unnamed : r->group.trimmed();
            if (!groups.contains(g))
                groups << g;
        }
        if (s.key == QLatin1String("externalInterface")) { // 3.3.1 is fixed by the standard
            m_doc.heading(s.level + 1, QStringLiteral("Interface identification and diagrams"));
            m_doc.paragraph(QStringLiteral("The external interfaces are:"));
            for (const QString &g : std::as_const(groups))
                m_doc.paragraph(QStringLiteral("\u2022 ") + g, QStringLiteral("RequirementText"));
        }
        for (const QString &g : std::as_const(groups)) {
            m_doc.heading(s.level + 1, g);
            for (const Requirement *r : std::as_const(reqs))
                if ((r->group.trimmed().isEmpty() ? unnamed : r->group.trimmed()) == g)
                    requirement(*r);
        }
    }

    void requirement(const Requirement &r)
    {
        m_doc.paragraph(QStringLiteral("[%1] ").arg(r.id) + r.title, QStringLiteral("RequirementHeading"));
        m_doc.paragraph(r.text.trimmed().isEmpty() ? QStringLiteral("(To be defined)") : r.text,
                        QStringLiteral("RequirementText"));
        const auto data = QStringLiteral("RequirementData");
        if (!r.rationale.trimmed().isEmpty())
            m_doc.labelled(QStringLiteral("Rationale"), r.rationale.trimmed(), data);
        m_doc.labelled(QStringLiteral("Qualification method"), methods(r), data);
        if (!r.parents.isEmpty())
            m_doc.labelled(QStringLiteral("Traces to"), r.parents.join(QStringLiteral(", ")), data);
    }

    static QString methods(const Requirement &r)
    {
        return r.verification.isEmpty() ? QStringLiteral("To be determined")
                                        : labelsOf(verificationMethods(), r.verification);
    }

    void precedence()
    {
        if (m_reqs.isEmpty())
            return;
        Table t{QStringLiteral("Criticality of requirements"), {"Criticality", "Requirements"}, {}, {20, 80}};
        for (const Choice &c : criticalities()) {
            QStringList ids;
            for (const Requirement *r : m_reqs)
                if (r->criticality == c.key)
                    ids << r->id;
            if (!ids.isEmpty())
                t.rows << QStringList{c.label, ids.join(QStringLiteral(", "))};
        }
        m_doc.table(t);
    }

    void qualification()
    {
        if (m_reqs.isEmpty())
            return;
        Table t{QStringLiteral("Qualification methods"), {"Requirement", "Title", "Qualification method"}, {}, {20, 50, 30}};
        for (const Requirement *r : m_reqs)
            t.rows << QStringList{r->id, r->title, methods(*r)};
        m_doc.table(t);
    }

    void traceability()
    {
        if (m_c.parent.isEmpty()) {
            m_doc.paragraph(QStringLiteral("This paragraph does not apply to a system-level specification."));
            return;
        }
        if (m_reqs.isEmpty()) {
            m_doc.paragraph(QStringLiteral("No requirements have been defined yet."));
            return;
        }
        Table up{QStringLiteral("Traceability to higher-level requirements"),
                 {"Requirement", "Title", "Higher-level requirements"}, {}, {20, 45, 35}};
        QMap<QString, QStringList> down;
        for (const Requirement *r : m_reqs) {
            up.rows << QStringList{r->id, r->title,
                                   r->parents.isEmpty() ? QStringLiteral("None (derived requirement)")
                                                        : r->parents.join(QStringLiteral(", "))};
            for (const QString &parent : r->parents) {
                const Requirement *source = m_p.requirement(parent);
                if (source && source->component != m_c.code)
                    down[parent] << r->id;
            }
        }
        m_doc.table(up);
        if (down.isEmpty())
            return;
        Table t{QStringLiteral("Traceability from higher-level requirements allocated to this item"),
                {"Higher-level requirement", "Title", "Requirements of this item"}, {}, {20, 45, 35}};
        QStringList sources = down.keys();
        std::sort(sources.begin(), sources.end(), idLess);
        for (const QString &id : std::as_const(sources))
            t.rows << QStringList{id, m_p.requirement(id)->title, down[id].join(QStringLiteral(", "))};
        m_doc.table(t);
    }

    const Project &m_p;
    const Component &m_c;
    const SpecOptions m_o;
    const SpecKind m_kind;
    const QVector<const Requirement *> m_reqs;
    DocxBuilder m_doc;
};

} // namespace

QString documentNumber(const Project &p, const Component &c, const QString &abbreviation)
{
    return p.info.documentNumber.isEmpty() ? QString()
                                           : QStringLiteral("%1-%2-%3").arg(p.info.documentNumber, c.code, abbreviation);
}

void writeCover(DocxBuilder &doc, const Project &p, const Component &c, const QString &title, const QString &abbreviation)
{
    const ProjectInfo &i = p.info;
    QVector<QPair<QString, QString>> lines;
    const auto add = [&](const char *style, const QString &label, const QString &text) {
        if (!text.trimmed().isEmpty())
            lines.append({QLatin1String(style), label + text.trimmed()});
    };
    const QString number = documentNumber(p, c, abbreviation);
    add("CoverNumber", {}, number);
    add("CoverNumber", QStringLiteral("Version "), i.version);
    add("CoverNumber", {}, i.date);
    add("Title", {}, QStringLiteral("%1 (%2)").arg(title, abbreviation));
    add("Subtitle", {}, QStringLiteral("for the"));
    add("Subtitle", {}, QStringLiteral("%1 (%2)").arg(c.name, c.code));
    if (!c.parent.isEmpty())
        add("Subtitle", {}, i.name);
    add("CoverText", QStringLiteral("Contract No. "), i.contractNumber);
    add("CoverText", QStringLiteral("CDRL Item No. "), i.cdrlItem);
    add("CoverText", QStringLiteral("Prepared for:\n"), i.preparedFor);
    add("CoverText", QStringLiteral("Prepared by:\n"), i.preparedBy);
    add("CoverText", {}, i.distribution);
    doc.setTitlePage(lines);
    doc.setHeader(QStringLiteral("%1 for %2").arg(abbreviation, c.name),
                  number.isEmpty() ? QStringLiteral("Version ") + i.version : number + QStringLiteral("  v") + i.version);
    doc.setMarking(i.classification.trimmed());
    doc.setProperties(QStringLiteral("%1 for %2").arg(title, c.name), i.preparedBy);
}

QString defaultSectionText(const Project &p, const Component &c, const QString &key)
{
    const SpecKind kind = specKindFor(c.kind);
    if (key == QLatin1String("identification")) {
        const QString item = c.parent.isEmpty() ? QStringLiteral("the %1 (%2)").arg(c.name, c.code)
                                                : QStringLiteral("the %1 (%2) of the %3").arg(c.name, c.code, p.info.name);
        return QStringLiteral("This %1 applies to %2, version %3.").arg(specLongName(kind), item, p.info.version);
    }
    if (key == QLatin1String("overview"))
        return c.description.trimmed();
    if (key == QLatin1String("documentOverview"))
        return QStringLiteral("This document specifies the requirements for the %1 and the methods used to ensure that "
                              "each requirement has been met. It follows the Data Item Description %2 of MIL-STD-498.")
            .arg(c.name, specDid(kind));
    if (key == QLatin1String("precedence"))
        return QStringLiteral("The criticality assigned to each requirement is given below. Requirements of equal "
                              "criticality have equal weight.");
    if (key == QLatin1String("qualification"))
        return QStringLiteral(
            "The following qualification methods are used:\n"
            "a. Demonstration: operation of the item, or a part of it, that relies on observable functional operation "
            "not requiring instrumentation, special test equipment or subsequent analysis.\n"
            "b. Test: operation of the item, or a part of it, using instrumentation or other special test equipment to "
            "collect data for later analysis.\n"
            "c. Analysis: processing of accumulated data obtained from other qualification methods, such as reduction, "
            "interpretation or extrapolation of test results.\n"
            "d. Inspection: visual examination of the item, its code, documentation, etc.\n"
            "e. Special qualification methods: any special methods, such as special tools, techniques, procedures, "
            "facilities and acceptance limits.");
    return {};
}

bool exportSpec(const Project &p, const QString &code, const SpecOptions &options, const QString &path, QString &error)
{
    const Component *c = p.component(code);
    if (!c) {
        error = QStringLiteral("Unknown component \"%1\".").arg(code);
        return false;
    }
    return SpecWriter(p, *c, options).write(path, error);
}

} // namespace rm
