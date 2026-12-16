#include "exchangeio.h"
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cmath>

static const QStringList fields = {"at","from","to","amount","rate","result"};
static const QString csvHeader = "at,from,to,amount,rate,result";
static const QString csvVersion = "formatVersion,1";
static QString number(double x) { return QString::number(x, 'g', 17); }
static QStringList values(const Record &r) {
    return {r.at,r.from,r.to,number(r.amount),number(r.rate),number(r.result)};
}
QString Record::key() const { return values(*this).join(','); }
QString extension(Format f) {
    if (f == Format::Json) return "json";
    if (f == Format::Xml) return "xml";
    return "csv";
}
static bool decode(const QStringList &v, Record &r) {
    static const QRegularExpression currency("^[A-Z]{3}$");
    if (v.size() != fields.size() || !QDateTime::fromString(v[0],Qt::ISODateWithMs).isValid() ||
        !currency.match(v[1]).hasMatch() || !currency.match(v[2]).hasMatch()) return false;
    bool a,b,c;
    r = {v[0],v[1],v[2],v[3].toDouble(&a),v[4].toDouble(&b),v[5].toDouble(&c)};
    return a && b && c && r.amount >= 0 && r.rate > 0 && r.result >= 0 &&
           std::isfinite(r.amount) && std::isfinite(r.rate) && std::isfinite(r.result);
}
bool writeJournal(Format f, const QString &path, const QList<Record> &rows, Metrics &m, QString &error) {
    QElapsedTimer timer;
    timer.start();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { error = file.errorString(); return false; }
    bool written = true;
    if (f == Format::Xml) {
        QXmlStreamWriter xml(&file);
        xml.writeStartDocument();
        xml.writeStartElement("conversions");
        xml.writeAttribute("formatVersion","1");
        for (const auto &row : rows) {
            xml.writeStartElement("conversion");
            auto v = values(row);
            for (qsizetype i=0; i<fields.size(); ++i) xml.writeTextElement(fields[i],v[i]);
            xml.writeEndElement();
        }
        xml.writeEndElement();
        xml.writeEndDocument();
        written = !xml.hasError();
    } else {
        QByteArray bytes;
        if (f == Format::Json) {
            QJsonArray arr;
            for (const auto &r : rows)
                arr.append(QJsonObject{{"at",r.at},{"from",r.from},{"to",r.to},{"amount",r.amount},{"rate",r.rate},{"result",r.result}});
            bytes = QJsonDocument(QJsonObject{{"kind","conversions"},{"formatVersion",1},{"records",arr}}).toJson(QJsonDocument::Compact);
        } else {
            bytes = (csvVersion+'\n'+csvHeader+'\n').toUtf8();
            for (const auto &r : rows) bytes += (r.key()+'\n').toUtf8();
        }
        written = file.write(bytes) == bytes.size();
    }
    if (!written || !file.commit()) { error = file.errorString(); return false; }
    m = {QFileInfo(path).size(),timer.nsecsElapsed()/1000,0};
    return true;
}
bool readJournal(Format f, const QString &path, QList<Record> &rows, Metrics &m, QString &error) {
    QElapsedTimer timer;
    timer.start();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { error=file.errorString(); return false; }
    QList<Record> output;
    int skipped=0;
    auto accept=[&](const QStringList &v) { Record r; if (decode(v,r)) output.append(r); else ++skipped; };
    if (f == Format::Json) {
        QJsonParseError parse;
        auto doc=QJsonDocument::fromJson(file.readAll(),&parse);
        auto root=doc.object();
        if (parse.error != QJsonParseError::NoError || root.value("kind").toString()!="conversions" ||
            root.value("formatVersion").toInt()!=1 || !root.value("records").isArray()) {
            error="Неверный JSON или версия формата: "+parse.errorString(); return false;
        }
        const auto array=root.value("records").toArray();
        for (const auto item : array) {
            const auto o=item.toObject();
            QStringList v;
            for (const auto &field : fields) {
                const auto x=o.value(field);
                v << (x.isString() ? x.toString() : x.isDouble() ? number(x.toDouble()) : QString());
            }
            accept(v);
        }
    } else if (f == Format::Xml) {
        QXmlStreamReader xml(&file);
        if (!xml.readNextStartElement() || xml.name()!=QLatin1String("conversions") ||
            xml.attributes().value("formatVersion")!=QLatin1String("1")) {
            error="Неверный XML или версия формата"; return false;
        }
        while (xml.readNextStartElement()) {
            if (xml.name()!=QLatin1String("conversion")) { xml.skipCurrentElement(); continue; }
            QMap<QString,QString> row;
            while (xml.readNextStartElement()) {
                const auto name=xml.name().toString();
                if (fields.contains(name)) row[name]=xml.readElementText(QXmlStreamReader::SkipChildElements);
                else xml.skipCurrentElement();
            }
            if (xml.hasError()) {
                if (output.isEmpty()) { error=xml.errorString(); return false; }
                ++skipped;
                break;
            }
            QStringList v;
            for (const auto &field : fields) v << row.value(field);
            accept(v);
        }
        while (!xml.atEnd()) xml.readNext();
        if (xml.hasError() && skipped==0) { error=xml.errorString(); return false; }
    } else {
        if (QString::fromUtf8(file.readLine()).trimmed()!=csvVersion ||
            QString::fromUtf8(file.readLine()).trimmed()!=csvHeader) {
            error="Неверный заголовок CSV или версия формата"; return false;
        }
        while (!file.atEnd()) {
            auto line=QString::fromUtf8(file.readLine()).trimmed();
            if (!line.isEmpty()) accept(line.split(','));
        }
    }
    if (file.error()!=QFile::NoError) { error=file.errorString(); return false; }
    rows=output;
    m={file.size(),timer.nsecsElapsed()/1000,skipped};
    return true;
}
