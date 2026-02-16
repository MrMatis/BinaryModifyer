#ifndef BINARYMODIFYER_H
#define BINARYMODIFYER_H

#include<QByteArray>
#include<QDataStream>
#include<QFile>
#include<QString>
#include<QThread>
#include<QDir>
#include<QFileInfo>


class BinaryModifyer : public QObject
{
    Q_OBJECT;

private:
    QByteArray buffer;

public:
    BinaryModifyer(QObject *parent = nullptr);
    ~BinaryModifyer();

public slots:
    bool processFile(const QString &ipath, const QString &opath, const QByteArray &mask, bool deleteOrigin = false);
    bool processFilesPack(const QString &ipath, const QString &opath, const QByteArray &mask, bool deleteOrigin);
    void processSingleFile(const QString &ipath, const QString &opath, const QByteArray &mask, bool deleteOrigin);
    bool processSpecificFiles(const QString &dirPath, const QStringList &files, const QString &opath, const QByteArray &mask, bool deleteOrigin);



signals:
    void progressChanged(int percent);
    void finished(bool success);
    void packProgress(int current, int total);
    void packFinished(bool success);
    void errorMessage(const QString &msg);
    void fileStarted(const QString &fileName);
    void fileProcessed(const QString &fileName, bool success);

};

#endif // BINARYMODIFYER_H
