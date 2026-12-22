#ifndef PRINTERCONFIG_H
#define PRINTERCONFIG_H

#include <QObject>
#include <QList>
#include "printerprofile.h"

/**
 * @brief 打印机配置管理器，负责配置的持久化（JSON 文件）、增删改查、默认设置、导入导出
 */
class PrinterConfig : public QObject
{
    Q_OBJECT
public:
    explicit PrinterConfig(QObject *parent = nullptr);

    // 从磁盘加载配置
    void load();
    // 保存配置到磁盘
    bool save();

    const QList<PrinterProfile> &printers() const { return m_printers; }

    // 新增打印机（自动处理默认标记），返回索引
    int addPrinter(const PrinterProfile &p);
    // 更新指定索引的打印机
    void updatePrinter(int index, const PrinterProfile &p);
    // 删除指定索引的打印机
    void removePrinter(int index);

    // 默认打印机索引，无则返回 -1
    int defaultIndex() const;
    // 设置默认打印机
    void setDefault(int index);

    // 导出/导入（JSON 文件）
    bool exportTo(const QString &path);
    bool importFrom(const QString &path);

    // 配置文件路径
    static QString configFilePath();

private:
    QList<PrinterProfile> m_printers;
};

#endif // PRINTERCONFIG_H
