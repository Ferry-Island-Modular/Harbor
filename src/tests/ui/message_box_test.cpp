// The error dialog must be legible under every widget style the platform
// offers. Harbor draws white text on a dark palette; Qt's native Windows
// style paints QMessageBox's text area with the light Task Dialog panel
// instead of the palette, which left "Generation failed" dialogs blank.

#include <QApplication>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QStyle>
#include <QStyleFactory>
#include <catch2/catch_test_macros.hpp>
#include <map>

#include "ui/theme.h"

namespace {

int Luminance(QRgb pixel) {
    return qGray(pixel);
}

// Counts pixels in `rect` that stand out from its dominant (background)
// luminance. Text that is drawn the same colour as its background yields 0.
int CountContrastingPixels(const QImage& image, const QRect& rect) {
    std::map<int, int> histogram;
    for (int y = rect.top(); y <= rect.bottom(); ++y) {
        for (int x = rect.left(); x <= rect.right(); ++x) {
            ++histogram[Luminance(image.pixel(x, y))];
        }
    }
    int background = 0;
    int background_count = -1;
    for (const auto& [luminance, count] : histogram) {
        if (count > background_count) {
            background = luminance;
            background_count = count;
        }
    }
    constexpr int kMinDifference = 96;  // of 255
    int contrasting = 0;
    for (const auto& [luminance, count] : histogram) {
        if (std::abs(luminance - background) >= kMinDifference) {
            contrasting += count;
        }
    }
    return contrasting;
}

class ThemedAppFixture {
protected:
    ThemedAppFixture() : original_style_(QApplication::style()->name()) {
        fim::ui::ApplyAppTheme(*qApp);
    }
    ~ThemedAppFixture() {
        QApplication::setStyle(original_style_);
        qApp->setStyleSheet(QString());
    }

    QString original_style_;
};

}  // namespace

TEST_CASE_METHOD(ThemedAppFixture, "Message box text is legible under every available style",
                 "[ui][message_box]") {
    const QStringList styles = QStyleFactory::keys();
    REQUIRE_FALSE(styles.isEmpty());

    for (const QString& style : styles) {
        DYNAMIC_SECTION("style " << style.toStdString()) {
            QApplication::setStyle(style);

            QMessageBox box(QMessageBox::Warning, "Generation failed",
                            "Failed to generate wavetable bank from C:/Samples/input.wav");
            box.adjustSize();
            const QImage image = box.grab().toImage();

            const auto* label = box.findChild<QLabel*>("qt_msgbox_label");
            REQUIRE(label != nullptr);
            const QRect text_rect(label->mapTo(&box, QPoint(0, 0)), label->size());
            REQUIRE(image.rect().contains(text_rect));

            CHECK(CountContrastingPixels(image, text_rect) > 50);
        }
    }
}
