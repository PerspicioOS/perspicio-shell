// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
//
// Ferramenta do teste de integração. Abre janelas de teste e simula mouse e teclado pelo KWin:
//   shelltool window <identificador> <título> [normal|maximized|fullscreen] [largura altura]
//   shelltool input    (lê da entrada padrão: move X Y | click | rclick | press | release | wheel N | key CODIGO | wait MS)
// A simulação usa org_kde_kwin_fake_input, liberada só pelo arquivo .desktop temporário do teste.
#include <KWayland/Client/connection_thread.h>
#include <KWayland/Client/fakeinput.h>
#include <KWayland/Client/registry.h>

#include <QEventLoop>
#include <QGuiApplication>
#include <QPainter>
#include <QRasterWindow>
#include <QTextStream>
#include <QThread>

#include <linux/input-event-codes.h>

using namespace KWayland::Client;

class TestWindow : public QRasterWindow
{
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(QRect(QPoint(), size()), QColor("#f4f6fa"));
        p.fillRect(0, 0, width(), 40, QColor("#dfe5ee"));
        p.drawText(QRect(0, 0, width(), 40), Qt::AlignCenter, title());
    }
};

static int input()
{
    ConnectionThread *connection = ConnectionThread::fromApplication(qApp);
    Registry registry;
    FakeInput *fake = nullptr;
    QObject::connect(&registry, &Registry::fakeInputAnnounced, qApp, [&](quint32 name, quint32 version) {
        fake = registry.createFakeInput(name, version, qApp);
    });
    QEventLoop announced;
    QObject::connect(&registry, &Registry::interfacesAnnounced, &announced, &QEventLoop::quit);
    registry.create(connection);
    registry.setup();
    announced.exec();
    if (!fake) {
        QTextStream(stderr) << "o KWin não liberou a entrada simulada\n";
        return 1;
    }
    fake->authenticate(QStringLiteral("shelltool"), QStringLiteral("teste"));
    const auto settle = [&](int ms) { connection->roundtrip(); QThread::msleep(ms); };
    const auto key = [&](quint32 code) {
        fake->requestKeyboardKeyPress(code);
        settle(15);
        fake->requestKeyboardKeyRelease(code);
        settle(15);
    };
    // Uma linha de comandos por vez, com "ok" ao terminar. O programa fica aberto durante todo o teste:
    // se saísse, o KWin tiraria o único mouse do sistema sem avisar as janelas que ele não está mais lá.
    QTextStream in(stdin), out(stdout);
    out << "ok" << Qt::endl;
    QString line;
    while (in.readLineInto(&line)) {
        const QStringList args = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (int i = 0; i < args.size(); ++i) {
            const QString &command = args.at(i);
            const auto next = [&] { return args.value(++i).toDouble(); };
            if (command == QLatin1String("move")) {
                const double x = next(), y = next();
                fake->requestPointerMoveAbsolute(QPointF(x, y));
            } else if (command == QLatin1String("press")) {
                fake->requestPointerButtonPress(quint32(BTN_LEFT));
            } else if (command == QLatin1String("release")) {
                fake->requestPointerButtonRelease(quint32(BTN_LEFT));
            } else if (command == QLatin1String("click")) {
                fake->requestPointerButtonClick(quint32(BTN_LEFT));
            } else if (command == QLatin1String("rclick")) {
                fake->requestPointerButtonClick(quint32(BTN_RIGHT));
            } else if (command == QLatin1String("wheel")) {
                fake->requestPointerAxis(Qt::Vertical, next() * 15);
            } else if (command == QLatin1String("key")) {
                key(quint32(next()));
            } else if (command == QLatin1String("wait")) {
                settle(int(next()));
            }
            settle(30);
        }
        out << "ok" << Qt::endl;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments().mid(1);
    if (args.value(0) == QLatin1String("input"))
        return input();
    if (args.value(0) != QLatin1String("window"))
        return 2;
    QGuiApplication::setDesktopFileName(args.value(1));
    TestWindow window;
    window.setTitle(args.value(2));
    window.resize(args.value(4, QStringLiteral("500")).toInt(), args.value(5, QStringLiteral("320")).toInt());
    const QString mode = args.value(3);
    if (mode == QLatin1String("maximized"))
        window.showMaximized();
    else if (mode == QLatin1String("fullscreen"))
        window.showFullScreen();
    else
        window.show();
    return app.exec();
}
