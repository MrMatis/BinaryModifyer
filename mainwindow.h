#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QThread>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QCheckBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QSpinBox>
#include <QTimer>
#include <QRegularExpression>
#include "binarymodifyer.h"

class QLineEdit;
class QPushButton;
class QProgressBar;
class QLabel;
class QCheckBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void startProcessing();
    void updateProgress(int percent);
    void processingFinished(bool success);
    void packProcessingFinished(bool success);
    void showError(const QString &msg);
    void onStartStopClicked();
    void scanAndProcess();
    void setInputsEnabled(bool enabled);

private:
    QLineEdit *inputPathEdit;
    QLineEdit *outputPathEdit;
    QLineEdit *maskEdit;
    QPushButton *startButton;
    QProgressBar *progressBar;
    QCheckBox *removeCheckBox;
    QProgressBar *fileProgressBar;
    QLabel *currentFileLabel;

    QCheckBox *timerModeCheckBox;
    QSpinBox *intervalSpinBox;
    QTimer *scanTimer;
    bool isMonitoring;
    bool isWorking;
    QStringList processedFiles;


    bool validateMask();

    QThread *thread;
    BinaryModifyer *worker;
};

#endif
