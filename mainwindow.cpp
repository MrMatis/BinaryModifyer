#include "mainwindow.h"


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
    thread(nullptr),
    worker(nullptr)
{
    QWidget *central = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(central);

    inputPathEdit = new QLineEdit;
    outputPathEdit = new QLineEdit;
    maskEdit = new QLineEdit("14AB18BC");
    removeCheckBox = new QCheckBox;


    startButton = new QPushButton("Start");
    progressBar = new QProgressBar;
    progressBar->setRange(0, 100);
    MainWindow::updateProgress(0);

    currentFileLabel = new QLabel;
    currentFileLabel->setVisible(false);

    fileProgressBar = new QProgressBar;
    fileProgressBar->setRange(0, 100);
    fileProgressBar->setVisible(false);

    timerModeCheckBox = new QCheckBox("Periodic scanning");
    intervalSpinBox = new QSpinBox;
    intervalSpinBox->setRange(1, 3600);
    intervalSpinBox->setValue(10);
    intervalSpinBox->setSuffix(" sec");
    intervalSpinBox->setEnabled(false);

    connect(timerModeCheckBox, &QCheckBox::toggled, intervalSpinBox, &QSpinBox::setEnabled);

    layout->addWidget(new QLabel("Input file:"));
    layout->addWidget(inputPathEdit);

    layout->addWidget(new QLabel("Output file:"));
    layout->addWidget(outputPathEdit);

    layout->addWidget(new QLabel("Hex mask (8 symbols):"));
    layout->addWidget(maskEdit);

    removeCheckBox->setText("Remove origin");
    layout->addWidget(removeCheckBox);

    layout->addWidget(timerModeCheckBox);
    layout->addWidget(intervalSpinBox);

    scanTimer = new QTimer(this);
    scanTimer->setSingleShot(false);
    connect(scanTimer, &QTimer::timeout, this, &MainWindow::scanAndProcess);
    isMonitoring = false;
    isWorking = false;
    processedFiles.clear();

    layout->addWidget(startButton);

    layout->addWidget(currentFileLabel);
    layout->addWidget(fileProgressBar);
    layout->addWidget(progressBar);

    setCentralWidget(central);
    setWindowTitle("Binary Modifier");

    connect(startButton, &QPushButton::clicked, this, &MainWindow::onStartStopClicked);

    setFixedSize(550, 350);
}

MainWindow::~MainWindow() {}

void MainWindow::startProcessing()
{
    startButton->setEnabled(false);
    progressBar->setValue(0);

    QString ipath = inputPathEdit->text();
    QString opath = outputPathEdit->text();
    QByteArray mask = QByteArray::fromHex(maskEdit->text().toUtf8());

    if (!validateMask()) {
        showError(tr("Invalid mask format. Please enter a valid hexadecimal string."));
        startButton->setEnabled(true);
        return;
    }

    if (ipath.isEmpty()) {
        showError(tr("Empty input file path."));
        startButton->setEnabled(true);
        return;
    }

    bool isBatch = ipath.contains('*') || ipath.contains('?');

    if (isBatch) {
        if (opath.isEmpty()) {
            showError(tr("Output directory must be specified for batch processing."));
            startButton->setEnabled(true);
            return;
        }
    } else {
        if (opath == ipath) {
            QMessageBox::StandardButton reply = QMessageBox::question(
                this,
                tr("Equal paths"),
                tr("The output and input file paths are equal. Do you want to overwrite the input file?"),
                QMessageBox::Yes | QMessageBox::Cancel
                );
            if (reply == QMessageBox::Yes) {
                opath = ipath;
            } else {
                startButton->setEnabled(true);
                return;
            }
        }

        if (opath.isEmpty()) {
            QMessageBox::StandardButton reply = QMessageBox::question(
                this,
                tr("Output file not specified"),
                tr("The output file path is empty. Do you want to overwrite the input file?\n"
                   "If you press \"No\" output file name will be indexed"),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel
                );

            if (reply == QMessageBox::Yes) {
                opath = ipath;
            } else if (reply == QMessageBox::No) {
                int number = 1;
                bool indexed = false;
                while (!indexed) {
                    QString index = QString("(%1)").arg(number);
                    opath = ipath;
                    int dotIndex = opath.lastIndexOf('.');
                    if (dotIndex != -1) {
                        opath.insert(dotIndex, index);
                    } else {
                        opath += index;
                    }
                    QFile f(opath);
                    if (!f.exists()) {
                        indexed = true;
                    }
                    ++number;
                }
            } else {
                startButton->setEnabled(true);
                return;
            }
        }
    }

    thread = new QThread;
    worker = new BinaryModifyer;
    worker->moveToThread(thread);

    connect(worker, &BinaryModifyer::errorMessage, this, &MainWindow::showError);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    if (isBatch) {
        fileProgressBar->setVisible(true);
        fileProgressBar->setValue(0);
        currentFileLabel->setVisible(true);

        connect(worker, &BinaryModifyer::progressChanged, this, [this](int percent) {
            fileProgressBar->setValue(percent);
        });

        connect(worker, &BinaryModifyer::fileStarted, this, [this](const QString &fileName) {
            currentFileLabel->setText(tr("Processing: %1").arg(fileName));
        });

        connect(worker, &BinaryModifyer::packProgress, this, [this](int current, int total) {
            int percent = (current * 100) / total;
            progressBar->setValue(percent);
        });

        connect(worker, &BinaryModifyer::packFinished, this, &MainWindow::packProcessingFinished);
        connect(worker, &BinaryModifyer::packFinished, thread, &QThread::quit);

        connect(thread, &QThread::started, [=]() {
            worker->processFilesPack(ipath, opath, mask, removeCheckBox->isChecked());
        });
    } else {
        fileProgressBar->setValue(0);
        currentFileLabel->clear();
        fileProgressBar->setVisible(false);
        currentFileLabel->setVisible(false);

        connect(worker, &BinaryModifyer::progressChanged,
                this, &MainWindow::updateProgress);

        connect(worker, &BinaryModifyer::finished,
                this, &MainWindow::processingFinished);

        connect(worker, &BinaryModifyer::finished,
                thread, &QThread::quit);

        connect(thread, &QThread::started, [=]() {
            worker->processSingleFile(ipath, opath, mask, removeCheckBox->isChecked());
        });

    }

    thread->start();
}

void MainWindow::updateProgress(int percent)
{
    progressBar->setValue(percent);
}

void MainWindow::processingFinished(bool success)
{
    startButton->setEnabled(true);

    QMessageBox::information(this,
                             "Finished",
                             success ? "Success!" : "Failed.");
}

void MainWindow::packProcessingFinished(bool success) {
    isWorking = false;
    startButton->setEnabled(true);
    QMessageBox::information(this, "Batch Finished", success ? "All files processed successfully!" : "Some files failed.");
    setInputsEnabled(true);}

bool MainWindow::validateMask()
{
    QString text = maskEdit->text();
    if (text.size() != 8)
        return false;

    static QRegularExpression re("^[0-9A-Fa-f]{8}$");
    return re.match(text).hasMatch();
}

void MainWindow::showError(const QString &msg)
{
    QMessageBox::critical(this, "Error", msg);
}

void MainWindow::setInputsEnabled(bool enabled)
{
    inputPathEdit->setEnabled(enabled);
    outputPathEdit->setEnabled(enabled);
    maskEdit->setEnabled(enabled);
    removeCheckBox->setEnabled(enabled);
    timerModeCheckBox->setEnabled(enabled);
    intervalSpinBox->setEnabled(enabled && timerModeCheckBox->isChecked());
}

void MainWindow::onStartStopClicked()
{
    if (isMonitoring) {
        scanTimer->stop();
        isMonitoring = false;
        startButton->setText("Start");
        setInputsEnabled(true);
        return;
    }

    if (timerModeCheckBox->isChecked()) {
        QString ipath = inputPathEdit->text();
        QString opath = outputPathEdit->text();

        if (!ipath.contains('*') && !ipath.contains('?')) {
            showError("For periodic scanning, input path must contain wildcard (* or ?).");
            return;
        }
        if (opath.isEmpty()) {
            showError("Output directory must be specified.");
            return;
        }

        processedFiles.clear();
        isMonitoring = true;
        startButton->setText("Stop");
        setInputsEnabled(false);

        scanTimer->start(intervalSpinBox->value() * 1000);
        scanAndProcess();
    } else {
        startProcessing();
    }
}

void MainWindow::scanAndProcess()
{
    if (isWorking) return;

    QString ipath = inputPathEdit->text();
    QString opath = outputPathEdit->text();
    QByteArray mask = QByteArray::fromHex(maskEdit->text().toUtf8());

    if (!validateMask()) {
        showError("Invalid mask. Stopping timer.");
        scanTimer->stop();
        isMonitoring = false;
        startButton->setText("Start");
        setInputsEnabled(true);
        return;
    }

    QFileInfo pathInfo(ipath);
    QString dirPath = pathInfo.path();
    QString nameFilter = pathInfo.fileName();
    QDir dir(dirPath);
    if (!dir.exists()) return;

    QStringList allFiles = dir.entryList(QStringList() << nameFilter, QDir::Files);
    if (allFiles.isEmpty()) return;

    QStringList newFiles;
    for (const QString &file : allFiles) {
        if (!processedFiles.contains(file)) {
            newFiles << file;
        }
    }
    if (newFiles.isEmpty()) return;

    isWorking = true;

    QThread *batchThread = new QThread;
    BinaryModifyer *batchWorker = new BinaryModifyer;
    batchWorker->moveToThread(batchThread);

    connect(batchWorker, &BinaryModifyer::errorMessage, this, &MainWindow::showError);
    connect(batchThread, &QThread::finished, batchWorker, &QObject::deleteLater);
    connect(batchThread, &QThread::finished, batchThread, &QObject::deleteLater);
    connect(batchWorker, &BinaryModifyer::packFinished, batchThread, &QThread::quit);

    connect(batchWorker, &BinaryModifyer::progressChanged, this, [this](int percent) {
        fileProgressBar->setValue(percent);
    });

    connect(batchWorker, &BinaryModifyer::fileStarted, this, [this](const QString &fileName) {
        currentFileLabel->setText(tr("Processing: %1").arg(fileName));
    });

    connect(batchWorker, &BinaryModifyer::packProgress, this, [this](int current, int total) {
        int percent = (current * 100) / total;
        progressBar->setValue(percent);
    });

    connect(batchWorker, &BinaryModifyer::fileProcessed, this, [this](const QString &fileName, bool success) {
        if (success) {
            processedFiles.append(fileName);
        }
    });

    connect(batchWorker, &BinaryModifyer::packFinished, this, [this, newFiles](bool success) {
        isWorking = false;
        fileProgressBar->setVisible(false);
        currentFileLabel->setVisible(false);
        progressBar->setValue(0);
        if (!success) {
            showError("Some files failed to process.");
        }
    });

    dirPath = pathInfo.path();
    connect(batchThread, &QThread::started, [=]() {
        batchWorker->processSpecificFiles(dirPath,
                                          newFiles,
                                          opath,
                                          mask,
                                          removeCheckBox->isChecked());
    });


    fileProgressBar->setVisible(true);
    currentFileLabel->setVisible(true);

    batchThread->start();
}
