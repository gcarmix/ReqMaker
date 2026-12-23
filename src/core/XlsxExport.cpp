#include "XlsxExport.h"
#include "ZipWriter.h"

#include <QRegularExpression>

namespace rm {

namespace {

constexpr int kMaxCellChars = 32767; // Excel limits
constexpr int kMaxColumns = 16384;
const auto kXml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");

QString columnName(int index) // 0 -> A, 26 -> AA
{
    QString s;
    for (++index; index > 0; index = (index - 1) / 26)
        s.prepend(QChar('A' + (index - 1) % 26));
    return s;
}

QString cell(int col, int row, QString text, int style)
{
    const QString ref = columnName(col) + QString::number(row);
    if (text.isEmpty())
        return QStringLiteral("<c r=\"%1\" s=\"%2\"/>").arg(ref).arg(style);
    if (text.size() > kMaxCellChars) {
        const auto note = QStringLiteral(" [truncated: Excel cell limit]");
        text = text.left(kMaxCellChars - note.size()) + note;
    }
    // Concatenated rather than arg()-ed: the text may itself contain "%1".
    return QStringLiteral("<c r=\"") + ref + QStringLiteral("\" s=\"") + QString::number(style)
        + QStringLiteral("\" t=\"inlineStr\"><is><t xml:space=\"preserve\">") + xmlEscape(text)
        + QStringLiteral("</t></is></c>");
}

QByteArray sheetXml(const Table &t)
{
    QString x = kXml;
    x += QStringLiteral("<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                        "<sheetViews><sheetView workbookViewId=\"0\">"
                        "<pane xSplit=\"1\" ySplit=\"1\" topLeftCell=\"B2\" activePane=\"bottomRight\" state=\"frozen\"/>"
                        "</sheetView></sheetViews><cols>");
    const int columns = t.headers.size();
    for (int c = 0; c < columns; ++c)
        x += QStringLiteral("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>")
                 .arg(c + 1)
                 .arg(c < t.widths.size() ? t.widths[c] : 12);
    x += QStringLiteral("</cols><sheetData>");
    int row = 1;
    const auto addRow = [&](const QStringList &cells, int style) {
        x += QStringLiteral("<row r=\"%1\">").arg(row);
        for (int c = 0; c < cells.size(); ++c)
            x += cell(c, row, cells[c], style);
        x += QStringLiteral("</row>");
        ++row;
    };
    addRow(t.headers, 1);
    for (const QStringList &r : t.rows)
        addRow(r, 2);
    x += QStringLiteral("</sheetData><autoFilter ref=\"A1:%1%2\"/>"
                        "<pageSetup orientation=\"landscape\" fitToHeight=\"0\"/></worksheet>")
             .arg(columnName(columns - 1))
             .arg(row - 1);
    return x.toUtf8();
}

QString sheetName(const QString &title)
{
    static const QRegularExpression bad(QStringLiteral("[\\[\\]:*?/\\\\]"));
    return QString(title).replace(bad, QStringLiteral(" ")).left(31);
}

const char *kStyles =
    "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
    "<fonts count=\"2\"><font><sz val=\"10\"/><name val=\"Calibri\"/></font>"
    "<font><b/><sz val=\"10\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font></fonts>"
    "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill>"
    "<fill><patternFill patternType=\"gray125\"/></fill>"
    "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF1F3A5F\"/></patternFill></fill></fills>"
    "<borders count=\"2\"><border><left/><right/><top/><bottom/><diagonal/></border>"
    "<border><left style=\"thin\"><color rgb=\"FFBFBFBF\"/></left><right style=\"thin\"><color rgb=\"FFBFBFBF\"/></right>"
    "<top style=\"thin\"><color rgb=\"FFBFBFBF\"/></top><bottom style=\"thin\"><color rgb=\"FFBFBFBF\"/></bottom>"
    "<diagonal/></border></borders>"
    "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
    "<cellXfs count=\"3\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
    "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" "
    "applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\" wrapText=\"1\"/></xf>"
    "<xf numFmtId=\"49\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" "
    "applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf></cellXfs>"
    "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
    "</styleSheet>";

} // namespace

bool writeXlsx(const QVector<Table> &sheets, const QString &path, QString &error)
{
    const auto rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");
    const auto pkg = QStringLiteral("http://schemas.openxmlformats.org/package/2006");
    const auto mime = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.");
    QString types = kXml + QStringLiteral("<Types xmlns=\"%1/content-types\">"
                                          "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                                          "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                                          "<Override PartName=\"/xl/workbook.xml\" ContentType=\"%2sheet.main+xml\"/>"
                                          "<Override PartName=\"/xl/styles.xml\" ContentType=\"%2styles+xml\"/>")
                               .arg(pkg, mime);
    QString book = kXml + QStringLiteral("<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                                         "xmlns:r=\"%1\"><sheets>").arg(rel);
    QString bookRels = kXml + QStringLiteral("<Relationships xmlns=\"%1/relationships\">").arg(pkg);
    for (int i = 0; i < sheets.size(); ++i) {
        if (sheets[i].headers.size() > kMaxColumns) {
            error = QStringLiteral("\"%1\" has more columns than Excel supports.").arg(sheets[i].title);
            return false;
        }
        const QString n = QString::number(i + 1);
        types += QStringLiteral("<Override PartName=\"/xl/worksheets/sheet%1.xml\" ContentType=\"%2worksheet+xml\"/>")
                     .arg(n, mime);
        book += QStringLiteral("<sheet name=\"%2\" sheetId=\"%1\" r:id=\"rId%1\"/>")
                    .arg(n, xmlEscape(sheetName(sheets[i].title)));
        bookRels += QStringLiteral("<Relationship Id=\"rId%1\" Type=\"%2/worksheet\" Target=\"worksheets/sheet%1.xml\"/>")
                        .arg(n, rel);
    }
    types += QStringLiteral("</Types>");
    book += QStringLiteral("</sheets></workbook>");
    bookRels += QStringLiteral("<Relationship Id=\"rIdStyles\" Type=\"%1/styles\" Target=\"styles.xml\"/></Relationships>")
                    .arg(rel);

    ZipWriter zip;
    zip.add(QStringLiteral("[Content_Types].xml"), types.toUtf8());
    zip.add(QStringLiteral("_rels/.rels"),
            (kXml + QStringLiteral("<Relationships xmlns=\"%1/relationships\"><Relationship Id=\"rId1\" "
                                   "Type=\"%2/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>")
                        .arg(pkg, rel)).toUtf8());
    zip.add(QStringLiteral("xl/workbook.xml"), book.toUtf8());
    zip.add(QStringLiteral("xl/_rels/workbook.xml.rels"), bookRels.toUtf8());
    zip.add(QStringLiteral("xl/styles.xml"), kXml.toUtf8() + kStyles);
    for (int i = 0; i < sheets.size(); ++i)
        zip.add(QStringLiteral("xl/worksheets/sheet%1.xml").arg(i + 1), sheetXml(sheets[i]));
    return zip.save(path, error);
}

bool exportProjectXlsx(const Project &p, const QString &path, QString &error)
{
    return writeXlsx({projectInfoTable(p), requirementsTable(p), testsTable(p), testRunsTable(p), forwardMatrix(p), reverseMatrix(p),
                      testReverseMatrix(p), derivedGrid(p), testGrid(p)},
                     path, error);
}

} // namespace rm
