// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>
#include <QPixmapCache>
#include <QQuickWindow>
#include <QTextStream>

#include <KWindowEffects>

#include <malloc.h>
#include <unistd.h>

#include "services/notifications.h"
#include "core/sessionenv.h"
#include "ui/glyphprovider.h"
#include "ui/iconprovider.h"
#include "ui/shellcontrol.h"
#include "ui/themedefaults.h"

using namespace Qt::StringLiterals;

Q_IMPORT_QML_PLUGIN(PerspicioShellPlugin)

static int fail(const QString &message)
{
    QTextStream(stderr) << "perspicio-shell: " << message << "\n";
    return 1;
}

static int commandLine(int argc, char *argv[])
{
    QCoreApplication core(argc, argv);
    core.setApplicationName(u"perspicio-shell"_s);
    core.setApplicationVersion(QStringLiteral(PERSPICIO_SHELL_VERSION));
    const QStringList args = core.arguments();
    if (args.value(1) == "--save-session-env"_L1 || args.value(1) == "--restore-session-env"_L1) {
        if (::geteuid() == 0 || args.size() < 3)
            return 1;
        return (args.at(1) == "--save-session-env"_L1
                ? SessionEnvironment::save(args.at(2), args.mid(3))
                : args.size() == 3 && SessionEnvironment::restore(args.at(2))) ? 0 : 1;
    }
    QCommandLineParser parser;
    parser.setApplicationDescription(u"Perspicio Shell - barra superior, dock e lançador do Perspicio OS.\n"
                                     "É iniciada pela sessão \"Perspicio Shell\" da tela de login."_s);
    const QCommandLineOption help({u"h"_s, u"help"_s}, u"Mostra esta ajuda e sai."_s);
    const QCommandLineOption version({u"v"_s, u"version"_s}, u"Mostra a versão e sai."_s);
    const QCommandLineOption toggle(u"toggle"_s, u"Abre ou fecha um painel da shell em execução (launcher, network, sound, "
                                    "brightness, notifications, calendar ou power)."_s, u"painel"_s);
    const QCommandLineOption theme(u"prepare-theme"_s, u"Uso interno da sessão: escreve os padrões do tema do sistema numa pasta."_s, u"pasta"_s);
    parser.addOptions({help, version, toggle, theme});
    if (!parser.parse(core.arguments()) || !parser.positionalArguments().isEmpty()) {
        fail(parser.positionalArguments().isEmpty() ? parser.errorText() : u"argumento desconhecido"_s);
        return 2;
    }
    if (parser.isSet(help)) {
        QTextStream(stdout) << parser.helpText();
    } else if (parser.isSet(version)) {
        QTextStream(stdout) << "perspicio-shell " PERSPICIO_SHELL_VERSION "\n";
    } else if (parser.isSet(theme)) {
        if (::geteuid() == 0)
            return fail(u"não deve ser aberta como administrador (root)"_s);
        return ThemeDefaults::prepare(parser.value(theme)) ? 0 : 1;
    } else if (parser.isSet(toggle)) {
        QDBusMessage message = QDBusMessage::createMethodCall(u"org.perspicioos.Shell"_s, u"/Shell"_s,
                                                              u"org.perspicioos.Shell"_s, u"toggle"_s);
        message << parser.value(toggle);
        if (QDBusConnection::sessionBus().call(message).type() == QDBusMessage::ErrorMessage)
            return fail(u"a shell não está em execução"_s);
    }
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc > 1)
        return commandLine(argc, argv);
    if (::geteuid() == 0)
        return fail(u"não deve ser aberta como administrador (root)"_s);

    // Menos áreas de memória e devolução do que não está em uso: a shell fica aberta o dia todo
    ::mallopt(M_ARENA_MAX, 2);
    ::mallopt(M_TRIM_THRESHOLD, 128 * 1024);

    // Desenho pelo processador, como no Pulse: a barra e a dock quase nunca mudam, e o desfoque e as
    // animações de abrir são do KWin. Sem carregar o driver de vídeo, a shell usa um quarto da memória.
    // Para comparar: QT_QUICK_BACKEND=rhi perspicio-shell
    const bool software = !qEnvironmentVariableIsSet("QT_QUICK_BACKEND");
    if (software) {
        QQuickWindow::setSceneGraphBackend(u"software"_s);
        qputenv("QT_WAYLAND_DISABLE_HW_INTEGRATION", "1");
    }

    // Barra, dock e painéis são superfícies "layer-shell", que só existem no Wayland
    qputenv("QT_QPA_PLATFORM", "wayland");
    // Deixa a shell informar ao Qt onde o KWin pôs cada superfície; sem isso, ele acha que todas estão no
    // canto da tela e abre os menus da dock por cima dela
    qputenv("QT_WAYLAND_DISABLE_FIXED_POSITIONS", "1");
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"perspicio-shell"_s);
    app.setApplicationDisplayName(u"Perspicio Shell"_s);
    app.setApplicationVersion(QStringLiteral(PERSPICIO_SHELL_VERSION));
    QGuiApplication::setDesktopFileName(u"org.perspicioos.shell"_s);
    QGuiApplication::setQuitOnLastWindowClosed(false);    // trocar de monitor não encerra a shell
    QQuickStyle::setStyle(u"Basic"_s);
    QPixmapCache::setCacheLimit(2048); // KiB; also bounds Qt theme raster cache
    // A primeira resposta do KF6 sobre o desfoque é sempre "não": ela só prepara a pergunta ao KWin.
    // Feita já aqui, a WindowBlur da Perspicio UI recebe a resposta certa desde a primeira janela.
    KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind);

    ShellControl *control = ShellControl::instance();
    const auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface())
        return fail(u"o barramento D-Bus da sessão não está disponível"_s);
    if (bus.interface()->isServiceRegistered(u"org.perspicioos.Shell"_s))
        return fail(u"já existe uma Perspicio Shell nesta sessão"_s);
    if (!control->registerObject())
        return fail(u"não foi possível registrar /Shell no D-Bus"_s);
    if (!Notifications::instance()->registerService())
        qWarning("Outro programa já cuida das notificações desta sessão.");

    QQmlApplicationEngine engine;
    engine.addImageProvider(u"glyph"_s, new GlyphProvider);
    engine.addImageProvider(u"appicon"_s, new IconProvider);
    engine.loadFromModule("PerspicioShell", "Main");
    if (engine.rootObjects().isEmpty())
        return fail(u"a interface não pôde ser carregada (o pacote qml6-module-perspicio-ui está instalado?)"_s);

    // Valeram só para a shell: os aplicativos abertos por ela não podem herdar estas escolhas
    qunsetenv("QT_QPA_PLATFORM");
    qunsetenv("QT_WAYLAND_DISABLE_FIXED_POSITIONS");
    if (software)
        qunsetenv("QT_WAYLAND_DISABLE_HW_INTEGRATION");

    control->registerShortcut();
    if (!control->registerService())
        return fail(u"não foi possível registrar org.perspicioos.Shell no D-Bus"_s);
    return app.exec();
}
