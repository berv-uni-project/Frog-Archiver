#include <QApplication>
#include <QCoreApplication>
#include <QLabel>
#include <QtTest>

#include "about.h"

class TstAbout : public QObject {
  Q_OBJECT

private slots:
  // Validates: Requirements 2.4
  void versionLabelShowsApplicationVersion() {
    QCoreApplication::setApplicationVersion(QStringLiteral("9.8.7"));
    About about;
    auto *label = about.findChild<QLabel *>(QStringLiteral("versionLabel"));
    QVERIFY(label != nullptr);
    QVERIFY(label->text().contains(QStringLiteral("9.8.7")));
  }

  // Validates: Requirements 2.4
  void versionLabelFollowsVersionChange() {
    QCoreApplication::setApplicationVersion(QStringLiteral("1.2.3-4-gabc1234"));
    About about;
    auto *label = about.findChild<QLabel *>(QStringLiteral("versionLabel"));
    QVERIFY(label != nullptr);
    QVERIFY(label->text().contains(QStringLiteral("1.2.3-4-gabc1234")));
  }
};

QTEST_MAIN(TstAbout)
#include "tst_about.moc"
