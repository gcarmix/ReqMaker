#include "DocxBuilder.h"
#include "ZipWriter.h"

#include <QDateTime>

namespace rm {

namespace {

const auto kXml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
const auto kNs = QStringLiteral(
    " xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
    " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"");
constexpr int kTextWidth = 9638; // A4 less 2 cm margins, in twentieths of a point

QString run(const QString &text, const QString &props = {})
{
    QString out;
    const QStringList lines = text.split(u'\n');
    for (int i = 0; i < lines.size(); ++i) {
        out += QStringLiteral("<w:r>");
        if (!props.isEmpty())
            out += QStringLiteral("<w:rPr>") + props + QStringLiteral("</w:rPr>");
        if (i > 0)
            out += QStringLiteral("<w:br/>");
        out += QStringLiteral("<w:t xml:space=\"preserve\">") + xmlEscape(lines[i]) + QStringLiteral("</w:t></w:r>");
    }
    return out;
}

QString para(const QString &style, const QString &content, const QString &extraProps = {})
{
    return QStringLiteral("<w:p><w:pPr><w:pStyle w:val=\"") + style + QStringLiteral("\"/>") + extraProps
        + QStringLiteral("</w:pPr>") + content + QStringLiteral("</w:p>");
}

QString field(const QString &code, const QString &placeholder)
{
    return QStringLiteral("<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> %1 "
                          "</w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>%2</w:t></w:r>"
                          "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>")
        .arg(code, placeholder);
}

QString paragraphStyle(const char *id, const char *name, const char *basedOn, const QString &pPr, const QString &rPr,
                       const char *next = nullptr)
{
    QString s = QStringLiteral("<w:style w:type=\"paragraph\" w:styleId=\"%1\"%2><w:name w:val=\"%3\"/>")
                    .arg(QLatin1String(id), basedOn ? QString() : QStringLiteral(" w:default=\"1\""), QLatin1String(name));
    if (basedOn)
        s += QStringLiteral("<w:basedOn w:val=\"%1\"/>").arg(QLatin1String(basedOn));
    if (next)
        s += QStringLiteral("<w:next w:val=\"%1\"/>").arg(QLatin1String(next));
    return s + QStringLiteral("<w:qFormat/><w:pPr>") + pPr + QStringLiteral("</w:pPr><w:rPr>") + rPr
        + QStringLiteral("</w:rPr></w:style>");
}

QString spacing(int before, int after)
{
    return QStringLiteral("<w:spacing w:before=\"%1\" w:after=\"%2\"/>").arg(before).arg(after);
}

QString size(int halfPoints)
{
    return QStringLiteral("<w:sz w:val=\"%1\"/><w:szCs w:val=\"%1\"/>").arg(halfPoints);
}

QByteArray stylesXml()
{
    const auto bold = QStringLiteral("<w:b/>");
    const auto center = QStringLiteral("<w:jc w:val=\"center\"/>");
    const auto keep = QStringLiteral("<w:keepNext/>");
    QString s = kXml + QStringLiteral("<w:styles") + kNs
        + QStringLiteral("><w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Arial\" w:hAnsi=\"Arial\" "
                         "w:eastAsia=\"Arial\" w:cs=\"Arial\"/><w:sz w:val=\"21\"/><w:szCs w:val=\"21\"/>"
                         "<w:lang w:val=\"en-US\"/></w:rPr></w:rPrDefault></w:docDefaults>");
    s += paragraphStyle("Normal", "Normal", nullptr, {}, {});
    s += paragraphStyle("BodyText", "Body Text", "Normal", spacing(0, 120), {});
    for (int level = 1; level <= 4; ++level) {
        const QByteArray id = "Heading" + QByteArray::number(level), name = "heading " + QByteArray::number(level);
        s += paragraphStyle(id.constData(), name.constData(), "Normal",
                            keep + QStringLiteral("<w:numPr><w:ilvl w:val=\"%1\"/><w:numId w:val=\"1\"/></w:numPr>").arg(level - 1)
                                + spacing(level == 1 ? 360 : 240, 120)
                                + QStringLiteral("<w:outlineLvl w:val=\"%1\"/>").arg(level - 1),
                            bold + size(level == 1 ? 28 : level == 2 ? 24 : 22), "BodyText");
    }
    for (int level = 1; level <= 3; ++level) {
        const QByteArray id = "TOC" + QByteArray::number(level), name = "toc " + QByteArray::number(level);
        s += paragraphStyle(id.constData(), name.constData(), "Normal",
                            QStringLiteral("<w:tabs><w:tab w:val=\"right\" w:leader=\"dot\" w:pos=\"%1\"/></w:tabs>").arg(kTextWidth)
                                + spacing(level == 1 ? 100 : 20, 20)
                                + QStringLiteral("<w:ind w:left=\"%1\"/>").arg((level - 1) * 300),
                            level == 1 ? bold : QString());
    }
    s += paragraphStyle("Title", "Title", "Normal", spacing(1800, 240) + center, bold + size(40));
    s += paragraphStyle("Subtitle", "Subtitle", "Normal", spacing(120, 120) + center, size(28));
    s += paragraphStyle("CoverText", "Cover Text", "Normal", spacing(100, 100) + center, size(22));
    s += paragraphStyle("CoverNumber", "Cover Number", "Normal",
                        spacing(0, 60) + QStringLiteral("<w:jc w:val=\"right\"/>"), size(22));
    s += paragraphStyle("Marking", "Marking", "Normal", center, bold);
    s += paragraphStyle("ContentsHeading", "Contents Heading", "Normal", spacing(0, 200) + center, bold + size(28));
    s += paragraphStyle("RequirementHeading", "Requirement Heading", "Normal", keep + spacing(200, 60), bold,
                        "RequirementText");
    s += paragraphStyle("RequirementText", "Requirement Text", "Normal",
                        spacing(0, 80) + QStringLiteral("<w:ind w:left=\"360\"/>"), {});
    s += paragraphStyle("RequirementData", "Requirement Data", "Normal",
                        spacing(0, 40) + QStringLiteral("<w:ind w:left=\"360\"/>"),
                        QStringLiteral("<w:color w:val=\"404040\"/>") + size(18));
    s += paragraphStyle("Guidance", "Guidance", "Normal", spacing(0, 120),
                        QStringLiteral("<w:i/><w:color w:val=\"2F5597\"/>") + size(19));
    s += paragraphStyle("TableText", "Table Text", "Normal", spacing(30, 30), size(18));
    s += paragraphStyle("TableHeading", "Table Heading", "TableText", keep, bold);
    s += paragraphStyle("Caption", "caption", "Normal", keep + spacing(200, 80), bold + size(20));
    s += paragraphStyle("Header", "header", "Normal",
                        QStringLiteral("<w:tabs><w:tab w:val=\"right\" w:pos=\"%1\"/></w:tabs>").arg(kTextWidth), size(18));
    s += paragraphStyle("Footer", "footer", "Normal", center, size(18));
    return (s + QStringLiteral("</w:styles>")).toUtf8();
}

QByteArray numberingXml()
{
    QString s = kXml + QStringLiteral("<w:numbering") + kNs
        + QStringLiteral("><w:abstractNum w:abstractNumId=\"0\"><w:multiLevelType w:val=\"multilevel\"/>");
    QString pattern;
    for (int level = 0; level < 4; ++level) {
        pattern += (level ? QStringLiteral(".%") : QStringLiteral("%")) + QString::number(level + 1);
        s += QStringLiteral("<w:lvl w:ilvl=\"") + QString::number(level)
            + QStringLiteral("\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:pStyle w:val=\"Heading")
            + QString::number(level + 1) + QStringLiteral("\"/><w:suff w:val=\"space\"/><w:lvlText w:val=\"") + pattern
            + (level == 0 ? QStringLiteral(".") : QString())
            + QStringLiteral("\"/><w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\"0\" w:firstLine=\"0\"/></w:pPr></w:lvl>");
    }
    return (s + QStringLiteral("</w:abstractNum><w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num></w:numbering>"))
        .toUtf8();
}

} // namespace

void DocxBuilder::addHeading(int level, const QString &number, const QString &text, bool automaticNumber)
{
    const int n = m_toc.size() + 1;
    const QString bookmark = QStringLiteral("_Toc%1").arg(n, 8, 10, QLatin1Char('0'));
    m_toc.append({level, number, text, bookmark});
    const QString id = QString::number(n);
    const QString content = QStringLiteral("<w:bookmarkStart w:id=\"") + id + QStringLiteral("\" w:name=\"") + bookmark
        + QStringLiteral("\"/>") + run(automaticNumber ? text : number + u' ' + text)
        + QStringLiteral("<w:bookmarkEnd w:id=\"") + id + QStringLiteral("\"/>");
    m_body += para(QStringLiteral("Heading%1").arg(level), content,
                   automaticNumber ? QString()
                                   : QStringLiteral("<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"0\"/></w:numPr>"));
}

QString DocxBuilder::heading(int level, const QString &text)
{
    Q_ASSERT(level >= 1 && level <= 4);
    ++m_counters[level - 1];
    for (int i = level; i < 4; ++i)
        m_counters[i] = 0;
    QStringList parts;
    for (int i = 0; i < level; ++i)
        parts << QString::number(m_counters[i]);
    const QString number = parts.join(u'.');
    addHeading(level, level == 1 ? number + u'.' : number, text, true);
    return number;
}

void DocxBuilder::appendixHeading(const QString &letter, const QString &text)
{
    addHeading(1, letter + u'.', text, false);
}

void DocxBuilder::paragraph(const QString &text, const QString &style)
{
    for (const QString &line : text.split(u'\n'))
        if (!line.trimmed().isEmpty())
            m_body += para(style, run(line));
}

void DocxBuilder::labelled(const QString &label, const QString &text, const QString &style)
{
    m_body += para(style, run(label + QStringLiteral(": "), QStringLiteral("<w:b/>")) + run(text));
}

void DocxBuilder::table(const Table &t)
{
    int total = 0;
    QVector<int> widths;
    for (int i = 0; i < t.headers.size(); ++i) {
        widths << (i < t.widths.size() ? t.widths[i] : 12);
        total += widths.last();
    }
    for (int &w : widths)
        w = w * kTextWidth / total;

    m_body += para(QStringLiteral("Caption"), run(t.title));
    m_body += QStringLiteral("<w:tbl><w:tblPr><w:tblW w:w=\"%1\" w:type=\"dxa\"/><w:tblBorders>").arg(kTextWidth);
    for (const char *side : {"top", "left", "bottom", "right", "insideH", "insideV"})
        m_body += QStringLiteral("<w:%1 w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"808080\"/>").arg(QLatin1String(side));
    m_body += QStringLiteral("</w:tblBorders><w:tblLayout w:type=\"fixed\"/><w:tblCellMar><w:left w:w=\"80\" "
                             "w:type=\"dxa\"/><w:right w:w=\"80\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr><w:tblGrid>");
    for (const int w : std::as_const(widths))
        m_body += QStringLiteral("<w:gridCol w:w=\"%1\"/>").arg(w);
    m_body += QStringLiteral("</w:tblGrid>");

    const auto addRow = [&](const QStringList &cells, bool header) {
        m_body += QStringLiteral("<w:tr><w:trPr><w:cantSplit/>");
        if (header)
            m_body += QStringLiteral("<w:tblHeader/>");
        m_body += QStringLiteral("</w:trPr>");
        for (int i = 0; i < cells.size(); ++i) {
            m_body += QStringLiteral("<w:tc><w:tcPr><w:tcW w:w=\"%1\" w:type=\"dxa\"/>").arg(widths[i]);
            if (header)
                m_body += QStringLiteral("<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"D9E2F3\"/>");
            m_body += QStringLiteral("</w:tcPr>")
                + para(header ? QStringLiteral("TableHeading") : QStringLiteral("TableText"), run(cells[i]))
                + QStringLiteral("</w:tc>");
        }
        m_body += QStringLiteral("</w:tr>");
    };
    addRow(t.headers, true);
    for (const QStringList &row : t.rows)
        addRow(row, false);
    m_body += QStringLiteral("</w:tbl>") + para(QStringLiteral("BodyText"), {});
}

QString DocxBuilder::tocXml() const
{
    // The entries are written out so the contents are readable before Word refreshes the field.
    QString s = para(QStringLiteral("ContentsHeading"), run(QStringLiteral("Contents")),
                     QStringLiteral("<w:pageBreakBefore/>"));
    bool first = true;
    for (const TocEntry &e : m_toc) {
        if (e.level > 3)
            continue;
        QString content;
        if (first)
            content = QStringLiteral("<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText "
                                     "xml:space=\"preserve\"> TOC \\o &quot;1-3&quot; \\h \\z \\u </w:instrText></w:r>"
                                     "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>");
        first = false;
        content += QStringLiteral("<w:hyperlink w:anchor=\"") + e.bookmark + QStringLiteral("\">")
            + run(e.number + u' ' + e.text) + QStringLiteral("</w:hyperlink>");
        s += para(QStringLiteral("TOC%1").arg(e.level), content);
    }
    if (!first)
        s += QStringLiteral("<w:p><w:r><w:fldChar w:fldCharType=\"end\"/></w:r></w:p>");
    return s;
}

bool DocxBuilder::save(const QString &path, QString &error) const
{
    QString doc = kXml + QStringLiteral("<w:document") + kNs + QStringLiteral("><w:body>");
    for (const auto &line : m_titlePage)
        doc += para(line.first, run(line.second));
    doc += tocXml();
    doc += QStringLiteral("<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>") + m_body;
    doc += QStringLiteral("<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdHeader\"/>"
                          "<w:footerReference w:type=\"default\" r:id=\"rIdFooter\"/>"
                          "<w:headerReference w:type=\"first\" r:id=\"rIdHeaderFirst\"/>"
                          "<w:footerReference w:type=\"first\" r:id=\"rIdFooterFirst\"/>"
                          "<w:pgSz w:w=\"11906\" w:h=\"16838\"/>"
                          "<w:pgMar w:top=\"1418\" w:right=\"1134\" w:bottom=\"1134\" w:left=\"1134\" w:header=\"567\" "
                          "w:footer=\"567\" w:gutter=\"0\"/><w:titlePg/></w:sectPr></w:body></w:document>");

    const QString marking = m_marking.isEmpty() ? QString() : para(QStringLiteral("Marking"), run(m_marking));
    const QString headerLine = para(QStringLiteral("Header"),
                                    run(m_headerLeft) + QStringLiteral("<w:r><w:tab/></w:r>") + run(m_headerRight));
    const QString pageLine = para(QStringLiteral("Footer"),
                                  run(QStringLiteral("Page ")) + field(QStringLiteral("PAGE"), QStringLiteral("1"))
                                      + run(QStringLiteral(" of ")) + field(QStringLiteral("NUMPAGES"), QStringLiteral("1")));
    const auto part = [](const QString &tag, const QString &content) {
        const QString body = content.isEmpty() ? QStringLiteral("<w:p/>") : content;
        return (kXml + QStringLiteral("<w:") + tag + kNs + u'>' + body + QStringLiteral("</w:") + tag + u'>').toUtf8();
    };

    const auto rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");
    const auto pkg = QStringLiteral("http://schemas.openxmlformats.org/package/2006");
    const auto mime = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
    QString types = kXml + QStringLiteral("<Types xmlns=\"%1/content-types\"><Default Extension=\"rels\" "
                                          "ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                                          "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                                          "<Override PartName=\"/docProps/core.xml\" "
                                          "ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>")
                               .arg(pkg);
    QString docRels = kXml + QStringLiteral("<Relationships xmlns=\"%1/relationships\">").arg(pkg);
    const struct { const char *file, *type, *content, *id; } parts[] = {
        {"document", nullptr, "document.main+xml", nullptr},
        {"styles", "styles", "styles+xml", "rIdStyles"},
        {"numbering", "numbering", "numbering+xml", "rIdNumbering"},
        {"settings", "settings", "settings+xml", "rIdSettings"},
        {"header1", "header", "header+xml", "rIdHeader"},
        {"footer1", "footer", "footer+xml", "rIdFooter"},
        {"header2", "header", "header+xml", "rIdHeaderFirst"},
        {"footer2", "footer", "footer+xml", "rIdFooterFirst"},
    };
    for (const auto &p : parts) {
        types += QStringLiteral("<Override PartName=\"/word/%1.xml\" ContentType=\"%2%3\"/>")
                     .arg(QLatin1String(p.file), mime, QLatin1String(p.content));
        if (p.id)
            docRels += QStringLiteral("<Relationship Id=\"%1\" Type=\"%2/%3\" Target=\"%4.xml\"/>")
                           .arg(QLatin1String(p.id), rel, QLatin1String(p.type), QLatin1String(p.file));
    }

    ZipWriter zip;
    zip.add(QStringLiteral("[Content_Types].xml"), (types + QStringLiteral("</Types>")).toUtf8());
    zip.add(QStringLiteral("_rels/.rels"),
            (kXml + QStringLiteral("<Relationships xmlns=\"%1/relationships\">"
                                   "<Relationship Id=\"rId1\" Type=\"%2/officeDocument\" Target=\"word/document.xml\"/>"
                                   "<Relationship Id=\"rId2\" Type=\"%1/relationships/metadata/core-properties\" "
                                   "Target=\"docProps/core.xml\"/></Relationships>").arg(pkg, rel)).toUtf8());
    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    zip.add(QStringLiteral("docProps/core.xml"),
            (kXml + QStringLiteral("<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/"
                                   "core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" "
                                   "xmlns:dcterms=\"http://purl.org/dc/terms/\" "
                                   "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"><dc:title>")
             + xmlEscape(m_title) + QStringLiteral("</dc:title><dc:creator>") + xmlEscape(m_author)
             + QStringLiteral("</dc:creator><dcterms:created xsi:type=\"dcterms:W3CDTF\">") + now
             + QStringLiteral("</dcterms:created></cp:coreProperties>")).toUtf8());
    zip.add(QStringLiteral("word/document.xml"), doc.toUtf8());
    zip.add(QStringLiteral("word/_rels/document.xml.rels"), (docRels + QStringLiteral("</Relationships>")).toUtf8());
    zip.add(QStringLiteral("word/styles.xml"), stylesXml());
    zip.add(QStringLiteral("word/numbering.xml"), numberingXml());
    zip.add(QStringLiteral("word/settings.xml"),
            (kXml + QStringLiteral("<w:settings") + kNs + QStringLiteral("><w:updateFields w:val=\"true\"/></w:settings>")).toUtf8());
    zip.add(QStringLiteral("word/header1.xml"), part(QStringLiteral("hdr"), marking + headerLine));
    zip.add(QStringLiteral("word/footer1.xml"), part(QStringLiteral("ftr"), pageLine + marking));
    zip.add(QStringLiteral("word/header2.xml"), part(QStringLiteral("hdr"), marking));
    zip.add(QStringLiteral("word/footer2.xml"), part(QStringLiteral("ftr"), marking));
    return zip.save(path, error);
}

} // namespace rm
