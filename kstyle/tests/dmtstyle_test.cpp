// SPDX-License-Identifier: GPL-2.0-or-later

#include <QImage>
#include <QPainter>
#include <QPluginLoader>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStylePlugin>
#include <QtTest>

#include <memory>

class DmtStyleTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void wellsRecedeBelowTheWindowInBothPalettes()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        for (const QColor &surface : {QColor("#22262d"), QColor("#eceff2")}) {
            QPalette palette;
            palette.setColor(QPalette::Window, surface);
            palette.setColor(QPalette::WindowText, surface.lightness() < 128 ? Qt::white : Qt::black);

            QStyleOptionFrame frame;
            frame.state = QStyle::State_Enabled;
            frame.palette = palette;
            frame.rect = QRect(0, 0, 144, 48);

            QStyleOptionComboBox combo;
            combo.state = frame.state;
            combo.palette = palette;
            combo.rect = frame.rect;
            combo.frame = true;
            combo.subControls = QStyle::SC_ComboBoxFrame;

            const auto render = [&](auto draw) {
                QImage image(frame.rect.size(), QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                draw(&painter);
                painter.end();
                return image.pixelColor(frame.rect.center());
            };
            const QColor card = render([&](QPainter *painter) {
                style->drawPrimitive(QStyle::PE_FrameGroupBox, &frame, painter);
            });
            const QColor field = render([&](QPainter *painter) {
                style->drawPrimitive(QStyle::PE_FrameLineEdit, &frame, painter);
            });
            const QColor dropdown = render([&](QPainter *painter) {
                style->drawComplexControl(QStyle::CC_ComboBox, &combo, painter);
            });
            QCOMPARE(card.alpha(), 255);
            QVERIFY(card.lightness() < surface.lightness());
            QVERIFY(field.lightness() < card.lightness());
            QCOMPARE(dropdown, field);
        }
    }

    void glazeKeepsPrimaryAndToggleDistinct()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);
        QVERIFY(plugin->create(QStringLiteral("Darkly")) == nullptr);

        QStyleOptionButton button;
        button.rect = QRect(0, 0, 144, 44);
        button.state = QStyle::State_Enabled;
        button.palette.setColor(QPalette::Button, QColor("#343a50"));
        button.palette.setColor(QPalette::Highlight, QColor("#b8c5ff"));

        const auto paint = [&] {
            QImage image(button.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            style->drawPrimitive(QStyle::PE_PanelButtonCommand, &button, &painter);
            painter.end();
            return image;
        };

        const auto regular = paint();
        QCOMPARE(regular.pixelColor(button.rect.center()), button.palette.color(QPalette::Button));
        QCOMPARE(regular.pixelColor(0, 0).alpha(), 0);

        button.features = QStyleOptionButton::DefaultButton;
        const auto primary = paint();
        QCOMPARE(primary.pixelColor(button.rect.center()), button.palette.color(QPalette::Highlight));

        button.features = QStyleOptionButton::None;
        button.state |= QStyle::State_On;
        const auto toggled = paint();
        QVERIFY(toggled.pixelColor(button.rect.center()) != regular.pixelColor(button.rect.center()));
        QVERIFY(toggled.pixelColor(7, 7).alpha() > regular.pixelColor(7, 7).alpha());
    }
};

QTEST_MAIN(DmtStyleTest)
#include "dmtstyle_test.moc"
