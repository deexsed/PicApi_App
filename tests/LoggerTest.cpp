#include "core/Logger.h"
#include "core/Profiler.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <array>
#include <memory>

namespace {

constexpr int WorkerCount = 4;
constexpr int RecordsPerWorker = 25;

void emitLogMessages(const QString &directory)
{
    Logger logger;
    logger.openFile(directory);
    qCInfo(logApp) << "ready";
    qInfo() << "Qt informational noise";
    qWarning().noquote() << QStringLiteral("Qt warning\nsecond line\x1b");
    qCDebug(logApi) << "request detail";
    {
        const Profiler profile([] { return QStringLiteral("sample operation"); });
    }

    std::array<std::unique_ptr<QThread>, WorkerCount> workers;
    for (int worker = 0; worker < WorkerCount; ++worker) {
        workers[worker].reset(QThread::create([worker] {
            for (int index = 0; index < RecordsPerWorker; ++index) {
                qCInfo(logCache).noquote() << QStringLiteral("запись") << worker << index;
            }
        }));
        workers[worker]->start();
    }
    for (const auto &worker : workers) {
        worker->wait();
    }
}

} // namespace

class LoggerTest : public QObject
{
    Q_OBJECT

private slots:
    void output_data()
    {
        QTest::addColumn<bool>("debug");
        QTest::addColumn<bool>("fileAvailable");
        QTest::newRow("default") << false << true;
        QTest::newRow("debug") << true << true;
        QTest::newRow("file unavailable") << false << false;
    }

    void output()
    {
        QFETCH(bool, debug);
        QFETCH(bool, fileAvailable);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString logPath = directory.filePath("picapi.log");
        if (!fileAvailable) {
            QVERIFY(QDir().mkpath(logPath));
        }

        auto environment = QProcessEnvironment::systemEnvironment();
        environment.remove("QT_LOGGING_CONF");
        environment.remove("QT_LOGGING_RULES");
        if (debug) {
            environment.insert("QT_LOGGING_RULES", "picapi.api.debug=true;picapi.timing.debug=true");
        }

        QProcess child;
        child.setProcessEnvironment(environment);
        child.start(QCoreApplication::applicationFilePath(), {"--emit", directory.path()});
        QVERIFY2(child.waitForFinished(), qPrintable(child.errorString()));
        QCOMPARE(child.exitStatus(), QProcess::NormalExit);
        QCOMPARE(child.exitCode(), 0);

        const QByteArray console = child.readAllStandardError();
        QCOMPARE(console.count("INFO  [app] ready"), 1);
        QCOMPARE(console.count("WARN  [default] Qt warning\\nsecond line\\u001b"), 1);
        QCOMPARE(console.contains("DEBUG [api] request detail"), debug);
        QCOMPARE(console.contains("DEBUG [timing] sample operation"), debug);
        QVERIFY(!console.contains("[cache]"));
        QVERIFY(!console.contains("informational noise"));
        QCOMPARE(console.count("Cannot open log file"), fileAvailable ? 0 : 1);

        if (!fileAvailable) {
            return;
        }
        QFile file(logPath);
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.errorString()));
        const QByteArray contents = file.readAll();
        QCOMPARE(contents.count("INFO  [app] ready"), 1);
        QCOMPARE(contents.count("WARN  [default] Qt warning\\nsecond line\\u001b"), 1);
        QCOMPARE(contents.contains("DEBUG [api] request detail"), debug);
        QCOMPARE(contents.contains("DEBUG [timing] sample operation"), debug);
        QCOMPARE(contents.count('\n'), WorkerCount * RecordsPerWorker + (debug ? 4 : 2));
        for (int worker = 0; worker < WorkerCount; ++worker) {
            for (int index = 0; index < RecordsPerWorker; ++index) {
                const QByteArray record = QStringLiteral("Z INFO  [cache] запись %1 %2\n")
                                              .arg(worker).arg(index).toUtf8();
                QCOMPARE(contents.count(record), 1);
            }
        }
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const auto arguments = app.arguments();
    if (arguments.size() == 3 && arguments.at(1) == "--emit") {
        emitLogMessages(arguments.at(2));
        return 0;
    }

    LoggerTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "LoggerTest.moc"
