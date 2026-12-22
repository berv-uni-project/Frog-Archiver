#include "about.h"
#include "ui_about.h"
#include <QCoreApplication>
#include <QStyle>

About::About(QWidget *parent) : QDialog(parent), ui(new Ui::About) {
  ui->setupUi(this);
  ui->versionLabel->setText(
      tr("Version : %1").arg(QCoreApplication::applicationVersion()));
  ui->pushButton->setIcon(style()->standardIcon(QStyle::SP_DialogCloseButton));
  ui->pushButton->setIconSize(
      QSize(fontMetrics().height(), fontMetrics().height()));
  connect(ui->pushButton, &QPushButton::clicked, this, &QDialog::close);
}

About::~About() { delete ui; }
