// Builds a Word document with styles, numbered headings, a table of contents, header and footer.
#pragma once
#include "Trace.h"

namespace rm {

class DocxBuilder {
public:
    // Title page and running header/footer
    void setTitlePage(const QVector<QPair<QString, QString>> &styledLines) { m_titlePage = styledLines; }
    void setHeader(const QString &left, const QString &right) { m_headerLeft = left, m_headerRight = right; }
    void setMarking(const QString &marking) { m_marking = marking; } // security marking on every page
    void setProperties(const QString &title, const QString &author) { m_title = title, m_author = author; }

    QString heading(int level, const QString &text); // returns the number, e.g. "3.2.1"
    void appendixHeading(const QString &letter, const QString &text);
    void paragraph(const QString &text, const QString &style = QStringLiteral("BodyText")); // one per line of text
    void labelled(const QString &label, const QString &text, const QString &style); // "Label: text", bold label
    void table(const Table &t);

    bool save(const QString &path, QString &error) const;

private:
    struct TocEntry {
        int level;
        QString number, text, bookmark;
    };
    void addHeading(int level, const QString &number, const QString &text, bool automaticNumber);
    QString tocXml() const;

    QString m_body;
    QVector<QPair<QString, QString>> m_titlePage; // style, text
    QVector<TocEntry> m_toc;
    int m_counters[4] = {0, 0, 0, 0};
    QString m_headerLeft, m_headerRight, m_marking, m_title, m_author;
};

} // namespace rm
