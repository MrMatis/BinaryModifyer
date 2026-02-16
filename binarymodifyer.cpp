#include "binarymodifyer.h"

BinaryModifyer::BinaryModifyer(QObject *parent) : QObject(parent) {}

BinaryModifyer::~BinaryModifyer(){};

bool BinaryModifyer::processFile(const QString &ipath, const QString &opath, const QByteArray &mask, bool deleteOrigin) {
    if (mask.isEmpty()) {
        emit errorMessage("ERROR: mask is empty");
        return false;
    }

    bool inPlace = (ipath == opath);

    QFile file(ipath);
    QIODevice::OpenMode mode = inPlace ? QIODevice::ReadWrite : QIODevice::ReadOnly;
    if (!file.open(mode)) {
        emit errorMessage("ERROR: cannot open input file");
        return false;
    }

    QFile outFile;
    if (!inPlace) {
        QFileInfo outInfo(opath);
        QDir outDir = outInfo.dir();
        if (!outDir.exists()) {
            if (!outDir.mkpath(".")) {
                emit errorMessage("Cannot create output directory: " + outDir.path());
                file.close();
                return false;
            }
        }

        outFile.setFileName(opath);
        if (!outFile.open(QIODevice::WriteOnly)) {
            emit errorMessage("ERROR: cannot open output file");
            file.close();
            return false;
        }
    }

    const qint64 blockSize = 64 * 1024;
    qint64 totalBytes = file.size();
    if (totalBytes == 0) {
        emit errorMessage("Error zero file size.");
        file.close();
        if (!inPlace) outFile.close();
        return false;
    }

    qint64 processedBytes = 0;
    int maskSize = mask.size();
    QByteArray buffer;

    while (processedBytes < totalBytes) {
        buffer = file.read(blockSize);
        qint64 bytesRead = buffer.size();
        if (bytesRead <= 0) break;

        qint64 blockStart = file.pos() - bytesRead;

        for (qint64 i = 0; i < bytesRead; ++i)
            buffer[i] = buffer[i] ^ mask[(processedBytes + i) % maskSize];

        if (inPlace) {
            if (!file.seek(blockStart)) {
                emit errorMessage("Error seeking in file.");
                file.close();
                return false;
            }
            qint64 bytesWritten = file.write(buffer);
            if (bytesWritten != bytesRead) {
                emit errorMessage("Error writing to file.");
                file.close();
                return false;
            }
        } else {
            qint64 bytesWritten = outFile.write(buffer);
            if (bytesWritten != bytesRead) {
                emit errorMessage("Error writing to output file.");
                file.close();
                outFile.close();
                return false;
            }
        }

        processedBytes += bytesRead;
        int percent = static_cast<int>((processedBytes * 100) / totalBytes);
        emit progressChanged(percent);
    }

    file.close();

    if (!inPlace && deleteOrigin) {
        if (!QFile::remove(ipath)){
            emit errorMessage("Failed to remove source file: " + ipath);
        }
    }

    if (!inPlace) outFile.close();
    return true;
}

bool BinaryModifyer::processFilesPack(const QString &ipath, const QString &opath, const QByteArray &mask, bool deleteOrigin){

    QFileInfo pathInfo(ipath);
    QString dirPath = pathInfo.path();
    QString nameFilter = pathInfo.fileName();

    QDir dir(dirPath);
    if (!dir.exists()) {
        emit errorMessage("Directory does not exist: " + dirPath);
        emit packFinished(false);
        return false;
    }

    QStringList files = dir.entryList(QStringList() << nameFilter, QDir::Files);
    if (files.isEmpty()) {
        emit errorMessage("No files match the mask: " + nameFilter);
        emit packFinished(false);
        return false;
    }

    QDir outDir(opath);
    if (!outDir.exists()) {
        if (!outDir.mkpath(".")) {
            emit errorMessage("Cannot create output directory: " + opath);
            emit packFinished(false);
            return false;
        }
    }

    int total = files.size();
    int successCount = 0;

    for (int i = 0; i < total; ++i) {
        QString inFile = dir.absoluteFilePath(files[i]);
        QString outFile = outDir.filePath(files[i]);

        emit fileStarted(dir.absoluteFilePath(files[i]));
        bool ok = processFile(inFile, outFile, mask, deleteOrigin);
        if (ok) successCount++;
        emit fileProcessed(files[i], ok);

        emit packProgress(i + 1, total);
    }

    bool allSuccess = (successCount == total);
    emit packFinished(allSuccess);
    return allSuccess;
}

bool BinaryModifyer::processSpecificFiles(const QString &dirPath, const QStringList &files, const QString &opath, const QByteArray &mask, bool deleteOrigin)
{
    if (files.isEmpty()) {
        emit packFinished(true);
        return true;
    }

    QDir dir(dirPath);
    QDir outDir(opath);

    if (!outDir.exists()) {
        if (!outDir.mkpath(".")) {
            emit errorMessage("Cannot create output directory: " + opath);
            emit packFinished(false);
            return false;
        }
    }

    int total = files.size();
    int successCount = 0;

    for (int i = 0; i < total; ++i) {
        QString inFile = dir.absoluteFilePath(files[i]);
        QString outFile = outDir.filePath(files[i]);

        emit fileStarted(inFile);

        bool ok = processFile(inFile, outFile, mask, deleteOrigin);
        if (ok) successCount++;

        emit fileProcessed(files[i], ok);
        emit packProgress(i + 1, total);
    }

    bool allSuccess = (successCount == total);
    emit packFinished(allSuccess);
    return allSuccess;
}

void BinaryModifyer::processSingleFile(const QString &ipath, const QString &opath, const QByteArray &mask, bool deleteOrigin)
{
    bool ok = processFile(ipath, opath, mask, deleteOrigin);
    emit finished(ok);
}
