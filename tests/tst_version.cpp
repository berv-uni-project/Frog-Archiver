// Fixture-repository tests for cmake/Version.cmake.
// Also covers Requirements 1.1, 1.2, 1.3 with a property test.
// Covers Requirements 1.4, 1.5, 1.6, 1.7, 1.8 and 8.5.
#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <rapidcheck.h>

#include "support/generators.h"

class TstVersion : public QObject {
    Q_OBJECT

private:
    QString m_git;
    QString m_cmake;
    QString m_versionCmake;
    QTemporaryDir m_scriptDir;
    QString m_script;
    QString m_parseScript;

    // Runs a program, returns exit code and combined output.
    int run(const QString &program, const QStringList &args, const QString &cwd, QString *out = nullptr)
    {
        QProcess p;
        p.setWorkingDirectory(cwd);
        p.setProcessChannelMode(QProcess::MergedChannels);
        p.start(program, args);
        if (!p.waitForFinished(60000)) {
            p.kill();
            return -1;
        }
        if (out)
            *out = QString::fromLocal8Bit(p.readAll());
        return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
    }

    bool git(const QString &repo, const QStringList &args)
    {
        QStringList full{"-c", "user.name=Test", "-c", "user.email=test@example.com",
                         "-c", "commit.gpgsign=false", "-c", "tag.gpgsign=false"};
        full += args;
        return run(m_git, full, repo) == 0;
    }

    bool initRepo(const QString &repo)
    {
        return git(repo, {"init", "-q"}) && git(repo, {"commit", "--allow-empty", "-q", "-m", "first"});
    }

    // Resolves the version in `repo` using a cmake -P script. Returns the
    // "Building Frog Archiver: X" value, or an empty string on failure.
    QString resolve(const QString &repo, bool disableGit = false, QString *rawOutput = nullptr)
    {
        QStringList args;
        if (disableGit)
            args << "-DCMAKE_DISABLE_FIND_PACKAGE_Git=ON";
        args << QStringLiteral("-DSRC=%1").arg(repo) << "-P" << m_script;
        QString out;
        const int rc = run(m_cmake, args, repo, &out);
        if (rawOutput)
            *rawOutput = out;
        if (rc != 0)
            return QString();
        const QRegularExpression re(QStringLiteral("Building Frog Archiver: (\\S+)"));
        const auto m = re.match(out);
        return m.hasMatch() ? m.captured(1) : QString();
    }

private slots:
    void initTestCase()
    {
        m_cmake = QStandardPaths::findExecutable("cmake");
        if (m_cmake.isEmpty())
            QSKIP("cmake not found on PATH");
        m_git = QStandardPaths::findExecutable("git");
        if (m_git.isEmpty())
            QSKIP("git not found on PATH");

        // tests/tst_version.cpp -> <root>/cmake/Version.cmake
        m_versionCmake = QFileInfo(QStringLiteral(__FILE__)).absoluteDir().absoluteFilePath("../cmake/Version.cmake");
        m_versionCmake = QDir::cleanPath(m_versionCmake);
        QVERIFY2(QFile::exists(m_versionCmake), qPrintable(m_versionCmake));

        QVERIFY(m_scriptDir.isValid());
        m_script = m_scriptDir.filePath("resolve.cmake");
        QFile f(m_script);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        const QString body = QStringLiteral(
            "include(\"%1\")\n"
            "frog_resolve_version(9.8.7 \"${SRC}\")\n"
            "message(STATUS \"RESULT_NUMERIC=${FROG_VERSION_NUMERIC}\")\n").arg(m_versionCmake);
        f.write(body.toUtf8());
        f.close();

        m_parseScript = m_scriptDir.filePath("parse.cmake");
        QFile g(m_parseScript);
        QVERIFY(g.open(QIODevice::WriteOnly | QIODevice::Text));
        const QString parseBody = QStringLiteral(
            "include(\"%1\")\n"
            "frog_parse_git_describe(\"${DESCRIBE}\" P)\n"
            "if(NOT P_VALID)\n"
            "  message(FATAL_ERROR \"invalid\")\n"
            "endif()\n"
            "frog_format_version(\"${P_MAJOR}\" \"${P_MINOR}\" \"${P_PATCH}\" \"${P_COUNT}\" V)\n"
            "message(STATUS \"PARSED=${P_MAJOR},${P_MINOR},${P_PATCH},${P_COUNT};FORMATTED=${V}\")\n")
                                      .arg(m_versionCmake);
        g.write(parseBody.toUtf8());
    }

    void taggedCommit()
    {
        QTemporaryDir d;
        QVERIFY(d.isValid());
        QVERIFY(initRepo(d.path()));
        QVERIFY(git(d.path(), {"tag", "v1.2.3"}));
        QCOMPARE(resolve(d.path()), QStringLiteral("1.2.3"));
    }

    void commitAfterTag()
    {
        QTemporaryDir d;
        QVERIFY(d.isValid());
        QVERIFY(initRepo(d.path()));
        QVERIFY(git(d.path(), {"tag", "v1.2.3"}));
        QVERIFY(git(d.path(), {"commit", "--allow-empty", "-q", "-m", "second"}));
        QVERIFY(git(d.path(), {"commit", "--allow-empty", "-q", "-m", "third"}));
        QString raw;
        QCOMPARE(resolve(d.path(), false, &raw), QStringLiteral("1.2.3-2"));
        QVERIFY(raw.contains("RESULT_NUMERIC=1.2.3"));
    }

    void noTagsUsesFallback()
    {
        QTemporaryDir d;
        QVERIFY(d.isValid());
        QVERIFY(initRepo(d.path()));
        QCOMPARE(resolve(d.path()), QStringLiteral("9.8.7"));
    }

    void onlyNonMatchingTagsUsesFallback()
    {
        QTemporaryDir d;
        QVERIFY(d.isValid());
        QVERIFY(initRepo(d.path()));
        QVERIFY(git(d.path(), {"tag", "release-1"}));
        QVERIFY(git(d.path(), {"tag", "v1.2"}));
        QVERIFY(git(d.path(), {"tag", "1.2.3"}));
        QVERIFY(git(d.path(), {"tag", "v1.2.x"}));
        QCOMPARE(resolve(d.path()), QStringLiteral("9.8.7"));
    }

    void noRepositoryUsesFallback()
    {
        QTemporaryDir d;
        QVERIFY(d.isValid());
        QCOMPARE(resolve(d.path()), QStringLiteral("9.8.7"));
    }

    void gitDisabledUsesFallbackAndReportsStatus()
    {
        // The repository is tagged, so only the disabled Git package can
        // explain the fallback.
        QTemporaryDir d;
        QVERIFY(d.isValid());
        QVERIFY(initRepo(d.path()));
        QVERIFY(git(d.path(), {"tag", "v1.2.3"}));
        QString raw;
        QCOMPARE(resolve(d.path(), true, &raw), QStringLiteral("9.8.7"));
        QVERIFY2(raw.contains("-- Building Frog Archiver: 9.8.7"), qPrintable(raw));
        QVERIFY(raw.contains("RESULT_NUMERIC=9.8.7"));
    }

    // Feature: version-info-and-unit-tests, Property 1: Version parsing and formatting
    // **Validates: Requirements 1.1, 1.2, 1.3**
    void propertyVersionParsingAndFormatting()
    {
        const bool ok = rc::check(
            "describe strings parse into M.m.p-N and format as M.m.p or M.m.p-N",
            [this]() {
                const frogtest::GenDescribe d = *frogtest::genDescribeParts().as("describe");
                QString out;
                const int rcode = run(m_cmake,
                                      {QStringLiteral("-DDESCRIBE=%1").arg(QString::fromStdString(d.text)),
                                       "-P", m_parseScript},
                                      m_scriptDir.path(), &out);
                RC_ASSERT(rcode == 0);
                const QRegularExpression re(QStringLiteral("PARSED=(\\d+),(\\d+),(\\d+),(\\d+);FORMATTED=(\\S+)"));
                const auto m = re.match(out);
                RC_ASSERT(m.hasMatch());
                RC_ASSERT(m.captured(1).toInt() == d.major);
                RC_ASSERT(m.captured(2).toInt() == d.minor);
                RC_ASSERT(m.captured(3).toInt() == d.patch);
                RC_ASSERT(m.captured(4).toInt() == d.count);
                QString expected = QStringLiteral("%1.%2.%3").arg(d.major).arg(d.minor).arg(d.patch);
                if (d.count > 0)
                    expected += QStringLiteral("-%1").arg(d.count);
                RC_ASSERT(m.captured(5).toStdString() == expected.toStdString());
            });
        QVERIFY(ok);
    }
};

QTEST_APPLESS_MAIN(TstVersion)
#include "tst_version.moc"
