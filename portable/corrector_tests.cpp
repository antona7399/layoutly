#include "corrector.h"

#include <QCoreApplication>
#include <QDebug>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    const QList<QPair<QString, QString>> cases{
        {QStringLiteral("ghbdtn"), QStringLiteral("привет")},
        {QStringLiteral("руддщ"), QStringLiteral("hello")},
        {QStringLiteral("hello"), QStringLiteral("hello")},
        {QStringLiteral("привет"), QStringLiteral("привет")},
        {QStringLiteral("ghbdtn, мир!"), QStringLiteral("привет, мир!")},
        {QStringLiteral("Hello, GHBDTN!"), QStringLiteral("Hello, ПРИВЕТ!")},
    };
    for (const auto &test : cases) {
        const auto actual = autoedit::correctText(test.first);
        if (actual != test.second) {
            qCritical() << "Expected" << test.second << "from" << test.first
                        << "but got" << actual;
            return 1;
        }
    }
    return 0;
}
