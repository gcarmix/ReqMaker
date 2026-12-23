// Generates the MIL-STD-498 specification of one component.
#pragma once
#include "Project.h"

namespace rm {

class DocxBuilder;

struct SpecOptions {
    bool guidance = true; // print what the standard asks for in sections that are still empty
};

// SSS for systems, subsystems and HWCIs; SRS for CSCIs.
bool exportSpec(const Project &p, const QString &componentCode, const SpecOptions &options, const QString &path,
                QString &error);

// The text used for a section the user has not written, or empty if there is none.
QString defaultSectionText(const Project &p, const Component &c, const QString &sectionKey);

// Shared by all documents.
QString documentNumber(const Project &p, const Component &c, const QString &abbreviation); // empty if none is defined
void writeCover(DocxBuilder &doc, const Project &p, const Component &c, const QString &title, const QString &abbreviation);

} // namespace rm
