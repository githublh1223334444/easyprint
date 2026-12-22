#include "printerconfig.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QDebug>

PrinterConfig::PrinterConfig(QObject *parent)
    : QObject(parent)
{
}

QString PrinterConfig::configFilePath()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return dir + QStringLiteral("/printers.json");
}

void PrinterConfig::load()
{
    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return;  // 首次运行无配置文件
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        return;
    }
    m_printers.clear();
    const QJsonArray arr = doc.object()[QStringLiteral("printers")].toArray();
    for (const QJsonValue &v : arr) {
        m_printers.append(PrinterProfile::fromJson(v.toObject()));
    }
}

bool PrinterConfig::save()
{
    QString path = configFilePath();
    QDir dir = QFileInfo(path).absoluteDir();
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }

    QJsonObject root;
    QJsonArray arr;
    for (const PrinterProfile &p : m_printers) {
        arr.append(p.toJson());
    }
    root[QStringLiteral("printers")] = arr;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "保存打印机配置失败:" << path << file.errorString();
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

int PrinterConfig::addPrinter(const PrinterProfile &p)
{
    PrinterProfile np = p;
    if (np.isDefault) {
        // 清除其他默认标记
        for (PrinterProfile &old : m_printers) {
            old.isDefault = false;
        }
    }
    m_printers.append(np);
    save();
    return m_printers.size() - 1;
}

void PrinterConfig::updatePrinter(int index, const PrinterProfile &p)
{
    if (index < 0 || index >= m_printers.size()) {
        return;
    }
    PrinterProfile np = p;
    if (np.isDefault) {
        for (int i = 0; i < m_printers.size(); ++i) {
            if (i != index) {
                m_printers[i].isDefault = false;
            }
        }
    }
    m_printers[index] = np;
    save();
}

void PrinterConfig::removePrinter(int index)
{
    if (index < 0 || index >= m_printers.size()) {
        return;
    }
    m_printers.removeAt(index);
    save();
}

int PrinterConfig::defaultIndex() const
{
    for (int i = 0; i < m_printers.size(); ++i) {
        if (m_printers[i].isDefault) {
            return i;
        }
    }
    return -1;
}

void PrinterConfig::setDefault(int index)
{
    if (index < 0 || index >= m_printers.size()) {
        return;
    }
    for (int i = 0; i < m_printers.size(); ++i) {
        m_printers[i].isDefault = (i == index);
    }
    save();
}

bool PrinterConfig::exportTo(const QString &path)
{
    QJsonObject root;
    QJsonArray arr;
    for (const PrinterProfile &p : m_printers) {
        arr.append(p.toJson());
    }
    root[QStringLiteral("printers")] = arr;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

bool PrinterConfig::importFrom(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        return false;
    }

    const QJsonArray arr = doc.object()[QStringLiteral("printers")].toArray();
    if (arr.isEmpty()) {
        return false;
    }

    QList<PrinterProfile> imported;
    for (const QJsonValue &v : arr) {
        imported.append(PrinterProfile::fromJson(v.toObject()));
    }

    // 合并：按名称去重，同名则跳过
    int added = 0;
    for (PrinterProfile &np : imported) {
        bool exists = false;
        for (const PrinterProfile &old : m_printers) {
            if (old.name == np.name) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            np.isDefault = false;  // 导入的不接管默认标记
            m_printers.append(np);
            ++added;
        }
    }
    if (added > 0) {
        save();
    }
    return added > 0;
}
