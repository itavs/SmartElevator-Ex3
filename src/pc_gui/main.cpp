#include "main_window.hpp"
#include <QApplication>
int main(int argc,char** argv){QApplication app(argc,argv);app.setApplicationName("SmartElevator Simulation Lab");smartelevator::MainWindow window;window.show();return app.exec();}
