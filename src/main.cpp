#include "mainwindow.h"
#include "version.h"
#include <QApplication>

int main(int argc, char *argv[]) {
  QApplication a(argc, argv);
  QApplication::setApplicationVersion(QStringLiteral(FROG_ARCHIVER_VERSION));
  MainWindow w;
  w.show();

  return a.exec();
}
