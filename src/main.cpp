#include <iostream>
#include <fstream>
#include <QApplication>
#include <QPushButton>
#include <QWidget>

using namespace std;

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QPushButton button("Hello World");
    button.show();
    return app.exec();
}   