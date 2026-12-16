#pragma once

#include <QApplication>

namespace fim::ui {

// Applies Harbor's look to the whole application: bundled fonts, the dark
// palette, and the style sheet compiled from styles/input.scss (embedded as
// the :/app.qss resource). Call once, before creating any widgets.
void ApplyAppTheme(QApplication& app);

}  // namespace fim::ui
