#include "database.h"
#include "mainwindow.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("BiegaiOsnildo"));
    QApplication::setOrganizationDomain(QStringLiteral("local.biegaiosnildo"));
    QApplication::setApplicationName(QStringLiteral("BiegaiOsnildo"));
    QApplication::setApplicationDisplayName(QStringLiteral("Biegai Osnildo • Controle de Fretes"));
    QApplication::setApplicationVersion(QStringLiteral("1.1.0"));

    DatabaseManager database;
    QString error;
    if (!database.open(&error)) {
        QMessageBox::critical(nullptr,
                              QStringLiteral("Falha ao iniciar"),
                              QStringLiteral("O aplicativo não conseguiu preparar o banco de dados.\n\n%1")
                                  .arg(error));
        return 1;
    }

    MainWindow window(database.database());
    window.show();
    return application.exec();
}
