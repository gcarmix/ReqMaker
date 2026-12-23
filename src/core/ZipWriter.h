// Minimal ZIP archive writer, the container of .docx and .xlsx files.
#pragma once
#include <QByteArray>
#include <QString>
#include <QVector>

namespace rm {

class ZipWriter {
public:
    void add(const QString &name, const QByteArray &data);
    QByteArray finish() const;
    bool save(const QString &path, QString &error) const;

private:
    struct Entry {
        QByteArray name;
        quint32 crc, packedSize, size, offset;
        quint16 method;
    };
    QByteArray m_body;
    QVector<Entry> m_entries;
};

QString xmlEscape(const QString &text); // also drops characters that XML 1.0 forbids

} // namespace rm
