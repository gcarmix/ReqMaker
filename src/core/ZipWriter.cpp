#include "ZipWriter.h"

#include <QSaveFile>
#include <array>

namespace rm {

namespace {

constexpr quint16 kVersion = 20;
constexpr quint16 kUtf8Flag = 0x0800;
constexpr quint16 kDosDate = (1 << 5) | 1; // 1980-01-01: identical data gives identical files

void put16(QByteArray &b, quint16 v)
{
    b.append(char(v & 0xff)).append(char(v >> 8));
}
void put32(QByteArray &b, quint32 v)
{
    put16(b, quint16(v & 0xffff));
    put16(b, quint16(v >> 16));
}

quint32 crc32(const QByteArray &data)
{
    static const auto table = [] {
        std::array<quint32, 256> t{};
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    quint32 crc = 0xffffffffu;
    for (const char ch : data)
        crc = table[(crc ^ quint8(ch)) & 0xff] ^ (crc >> 8);
    return crc ^ 0xffffffffu;
}

} // namespace

void ZipWriter::add(const QString &name, const QByteArray &data)
{
    Entry e;
    e.name = name.toUtf8();
    e.crc = crc32(data);
    e.size = quint32(data.size());
    e.offset = quint32(m_body.size());
    e.method = 0;
    QByteArray packed = data;
    if (!data.isEmpty()) {
        // qCompress gives: 4-byte size, 2-byte zlib header, raw deflate data, 4-byte checksum.
        const QByteArray z = qCompress(data, 9);
        packed = z.mid(6, z.size() - 10);
        e.method = 8;
    }
    e.packedSize = quint32(packed.size());

    put32(m_body, 0x04034b50);
    put16(m_body, kVersion);
    put16(m_body, kUtf8Flag);
    put16(m_body, e.method);
    put16(m_body, 0);
    put16(m_body, kDosDate);
    put32(m_body, e.crc);
    put32(m_body, e.packedSize);
    put32(m_body, e.size);
    put16(m_body, quint16(e.name.size()));
    put16(m_body, 0);
    m_body += e.name;
    m_body += packed;
    m_entries << e;
}

QByteArray ZipWriter::finish() const
{
    QByteArray dir;
    for (const Entry &e : m_entries) {
        put32(dir, 0x02014b50);
        put16(dir, kVersion);
        put16(dir, kVersion);
        put16(dir, kUtf8Flag);
        put16(dir, e.method);
        put16(dir, 0);
        put16(dir, kDosDate);
        put32(dir, e.crc);
        put32(dir, e.packedSize);
        put32(dir, e.size);
        put16(dir, quint16(e.name.size()));
        put16(dir, 0); // extra
        put16(dir, 0); // comment
        put16(dir, 0); // disk
        put16(dir, 0); // internal attributes
        put32(dir, 0); // external attributes
        put32(dir, e.offset);
        dir += e.name;
    }
    QByteArray out = m_body + dir;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, quint16(m_entries.size()));
    put16(out, quint16(m_entries.size()));
    put32(out, quint32(dir.size()));
    put32(out, quint32(m_body.size()));
    put16(out, 0);
    return out;
}

bool ZipWriter::save(const QString &path, QString &error) const
{
    QSaveFile file(path);
    const QByteArray data = finish();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}

QString xmlEscape(const QString &text)
{
    QString out;
    out.reserve(text.size() + 16);
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (c.isHighSurrogate() && i + 1 < text.size() && text[i + 1].isLowSurrogate()) {
            out += c;
            out += text[++i];
        } else if (c == u'&') {
            out += QLatin1String("&amp;");
        } else if (c == u'<') {
            out += QLatin1String("&lt;");
        } else if (c == u'>') {
            out += QLatin1String("&gt;");
        } else if (c == u'"') {
            out += QLatin1String("&quot;");
        } else if (c.isSurrogate() || c.unicode() >= 0xfffe
                   || (c.unicode() < 0x20 && c != u'\n' && c != u'\t')) {
            continue;
        } else {
            out += c;
        }
    }
    return out;
}

} // namespace rm
