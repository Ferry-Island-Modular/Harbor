// Entry point for tests that need a QApplication. Uses the offscreen
// platform unless the environment chooses another, so CI needs no display.

#include <QApplication>
#include <catch2/catch_session.hpp>

int main(int argc, char** argv) {
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QApplication app(argc, argv);
    return Catch::Session().run(argc, argv);
}
