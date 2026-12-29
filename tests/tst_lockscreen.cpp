// SPDX-License-Identifier: MIT
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QSignalSpy>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QPalette>
#include <QLocale>
#include <QQuickStyle>
#include <memory>

class Auth : public QObject {
    Q_OBJECT
    Q_PROPERTY(int state MEMBER state NOTIFY stateChanged)
    Q_PROPERTY(bool busy MEMBER busy NOTIFY busyChanged)
    Q_PROPERTY(bool unlocked MEMBER unlocked NOTIFY succeeded)
    Q_PROPERTY(bool hadPrompt MEMBER hadPrompt NOTIFY hadPromptChanged)
    Q_PROPERTY(QString prompt MEMBER prompt NOTIFY promptChanged)
    Q_PROPERTY(QString promptForSecret MEMBER promptForSecret NOTIFY promptForSecretChanged)
    Q_PROPERTY(QString infoMessage MEMBER infoMessage NOTIFY infoMessageChanged)
    Q_PROPERTY(QString errorMessage MEMBER errorMessage NOTIFY errorMessageChanged)
public:
    int state = 0, starts = 0, responses = 0;
    bool busy = false, unlocked = false, hadPrompt = false;
    QString prompt, promptForSecret, infoMessage, errorMessage;
    QByteArray received;
    Q_INVOKABLE void startAuthenticating() {
        if (state != 0) return;
        state = 1; ++starts; emit stateChanged();
    }
    Q_INVOKABLE void respond(const QByteArray &value) {
        ++responses; received = value; busy = true; emit busyChanged();
    }
    void request(bool isSecret = true) {
        busy = false; emit busyChanged(); hadPrompt = true; emit hadPromptChanged();
        if (isSecret) { promptForSecret = QStringLiteral("Password:"); emit promptForSecretChanged(); }
        else { prompt = QStringLiteral("Account:"); emit promptChanged(); }
    }
    void reject() {
        state = 0; busy = false; emit busyChanged(); emit stateChanged(); emit failed(0, this);
    }
    void accept(bool prompted) {
        hadPrompt = prompted; emit hadPromptChanged(); unlocked = true; emit succeeded();
    }
signals:
    void stateChanged();
    void busyChanged();
    void succeeded();
    void hadPromptChanged();
    void promptChanged();
    void promptForSecretChanged();
    void infoMessageChanged();
    void errorMessageChanged();
    void failed(int kind, QObject *backend);
    void noninteractiveInfo(int kind, QObject *backend);
    void noninteractiveError(int kind, QObject *backend);
};

class TestLockscreen : public QObject {
    Q_OBJECT
    std::unique_ptr<QQmlEngine> engine;
    std::unique_ptr<Auth> auth;
    std::unique_ptr<QQuickWindow> window;
    std::unique_ptr<QObject> object;
    QQuickItem *input = nullptr;
    QQuickItem *root = nullptr;
    QStringList warnings;

    void create(bool ready = true, int width = 1366, int height = 768) {
        engine = std::make_unique<QQmlEngine>();
        connect(engine.get(), &QQmlEngine::warnings, this, [this](const QList<QQmlError> &errors) {
            for (const auto &error : errors) warnings.append(error.toString());
        });
        auth = std::make_unique<Auth>();
        QQmlEngine::setObjectOwnership(auth.get(), QQmlEngine::CppOwnership);
        QQmlComponent component(engine.get(), QUrl::fromLocalFile(QStringLiteral(LOCK_VIEW)));
        object.reset(component.createWithInitialProperties({
            {"auth", QVariant::fromValue(static_cast<QObject*>(auth.get()))},
            {"userName", "Test User"}, {"locked", ready}, {"viewVisible", ready}
        }));
        QVERIFY2(object, qPrintable(component.errorString()));
        root = qobject_cast<QQuickItem*>(object.get()); QVERIFY(root);
        window = std::make_unique<QQuickWindow>();
        window->resize(width,height);
        root->setParentItem(window->contentItem());
        root->setWidth(width); root->setHeight(height);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        input = root->findChild<QQuickItem*>("lockInput"); QVERIFY(input);
        QCoreApplication::processEvents();
    }
    void submit() { QVERIFY(QMetaObject::invokeMethod(root, "submit")); }
    void type(const QString &text) { QVERIFY(input->setProperty("text", text)); }
private slots:
    void initTestCase() { QQuickStyle::setStyle("Basic"); }
    void cleanup() {
        input = nullptr; root = nullptr;
        object.reset(); window.reset(); auth.reset(); engine.reset();
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n'))); warnings.clear();
    }
    void graceAndNoPrematureUnlock() {
        create(false);
        QSignalSpy verified(root, SIGNAL(verified()));
        QCOMPARE(auth->starts, 0);
        submit(); QCOMPARE(auth->responses, 0);
        root->setProperty("viewVisible", true); QCOMPARE(auth->starts, 0);
        root->setProperty("locked", true); QCOMPARE(auth->starts, 1);
        submit(); QCOMPARE(auth->responses, 0); QCOMPARE(verified.size(), 0);
        auth->request();
        type("wrong"); submit(); QCOMPARE(auth->responses, 1);
        QCOMPARE(auth->received, QByteArray("wrong"));
        QCOMPARE(input->property("text").toString(), QString());
        submit(); QCOMPARE(auth->responses, 1); QCOMPARE(verified.size(), 0);
    }
    void wrongPasswordThenCorrect() {
        create();
        QSignalSpy verified(root, SIGNAL(verified()));
        auth->request(); type("invalid"); submit(); auth->reject();
        QCOMPARE(verified.size(), 0);
        QVERIFY(root->property("failed").toBool());
        QCOMPARE(input->property("text").toString(), QString());
        submit(); QCOMPARE(auth->responses, 1);
        QTRY_COMPARE_WITH_TIMEOUT(auth->starts, 2, 4500);
        auth->request(); type("test-valid"); submit();
        auth->accept(true); QCOMPARE(verified.size(), 1);
        QCOMPARE(input->property("text").toString(), QString());
    }
    void passwordlessNeedsAction() {
        create();
        QSignalSpy verified(root, SIGNAL(verified()));
        auth->accept(false);
        QCOMPARE(verified.size(), 0);
        submit(); QCOMPARE(verified.size(), 1);
        QCOMPARE(auth->responses, 0);
    }
    void multiPromptAndKeyboard() {
        create();
        auth->request();
        QTRY_VERIFY(input->hasActiveFocus());
        type("dummy-secret");
        QTest::keyClick(window.get(), Qt::Key_Return);
        QTRY_COMPARE(auth->responses, 1);
        auth->request(false);
        QTRY_VERIFY(input->isEnabled());
        QCOMPARE(input->property("echoMode").toInt(), 0); // Normal
        type("dummy-account"); submit();
        QCOMPARE(auth->received, QByteArray("dummy-account"));
        auth->request(true);
        QVERIFY(input->property("echoMode").toInt() != 0);
        type("erase"); QTest::keyClick(window.get(), Qt::Key_Escape);
        QCOMPARE(input->property("text").toString(), QString());
        type("erase on hide"); root->setProperty("viewVisible", false);
        QCOMPARE(input->property("text").toString(), QString());
    }
    void sessionTiles() {
        create(); auth->request();
        root->setProperty("canSwitchUser", true);
        root->setProperty("canSuspend", true);
        root->setProperty("canHibernate", false);
        auto *swap = root->findChild<QQuickItem*>("lockSwitchUser");
        auto *sleep = root->findChild<QQuickItem*>("lockSuspend");
        auto *hibernate = root->findChild<QQuickItem*>("lockHibernate");
        QVERIFY(swap); QVERIFY(sleep); QVERIFY(hibernate);
        QTRY_VERIFY(swap->isVisible()); QTRY_VERIFY(sleep->isVisible());
        QVERIFY(!hibernate->isVisible());
        QSignalSpy switched(root, SIGNAL(switchUser()));
        QSignalSpy suspended(root, SIGNAL(suspend()));
        type("dummy"); QVERIFY(QMetaObject::invokeMethod(swap, "clicked"));
        QCOMPARE(switched.size(), 1);
        QCOMPARE(input->property("text").toString(), QString());
        type("dummy"); QVERIFY(QMetaObject::invokeMethod(sleep, "clicked"));
        QCOMPARE(suspended.size(), 1);
        QCOMPARE(input->property("text").toString(), QString());
        QCOMPARE(auth->responses, 0);
        root->setProperty("canHibernate", true);
        QTRY_VERIFY(hibernate->isVisible());
    }
    void biometricFailureDoesNotDisablePassword() {
        create(); auth->request();
        emit auth->failed(1, auth.get());
        QVERIFY(input->isEnabled()); QVERIFY(!root->property("failed").toBool());
        QSignalSpy verified(root, SIGNAL(verified()));
        auth->accept(true); QCOMPARE(verified.size(), 1);
    }
    void entryPointUsesNativeContext() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto write = [&](const QString &relative, const QByteArray &data) {
            const auto path = tmp.filePath(relative);
            QDir().mkpath(QFileInfo(path).absolutePath());
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        };
        QVERIFY(write("org/kde/plasma/private/sessions/qmldir",
                      "module org.kde.plasma.private.sessions\nSessionManagement 2.0 SessionManagement.qml\n"));
        QVERIFY(write("org/kde/plasma/private/sessions/SessionManagement.qml",
                      "import QtQuick\nQtObject { property bool canSwitchUser: true; signal aboutToSuspend(); function switchUser() {} }"));
        QVERIFY(write("org/kde/plasma/private/keyboardindicator/qmldir",
                      "module org.kde.plasma.private.keyboardindicator\nKeyState 1.0 KeyState.qml\n"));
        QVERIFY(write("org/kde/plasma/private/keyboardindicator/KeyState.qml",
                      "import QtQuick\nQtObject { property int key; property bool locked: false }"));
        QVERIFY(write("org/kde/plasma/workspace/components/qmldir",
                      "module org.kde.plasma.workspace.components\nKeyboardLayoutSwitcher 2.0 KeyboardLayoutSwitcher.qml\n"));
        QVERIFY(write("org/kde/plasma/workspace/components/KeyboardLayoutSwitcher.qml",
                      "import QtQuick\nMouseArea { property bool hasMultipleKeyboardLayouts: false; property var layoutNames: ({shortName:'PT',longName:'Portuguese'}); property QtObject keyboardLayout: QtObject { function switchToNextLayout() {} } }"));
        QVERIFY(write("QtQuick/VirtualKeyboard/qmldir",
                      "module QtQuick.VirtualKeyboard\nInputPanel 1.0 InputPanel.qml\n"));
        QVERIFY(write("QtQuick/VirtualKeyboard/InputPanel.qml",
                      "import QtQuick\nItem { property bool active: false; height: 200 }"));
        QVERIFY(write("org/kde/breeze/components/qmldir",
                      "module org.kde.breeze.components\nClock 1.0 Clock.qml\nBattery 1.0 Battery.qml\n"));
        QVERIFY(write("org/kde/breeze/components/Clock.qml", "import QtQuick\nItem { width: 60; height: 60 }"));
        QVERIFY(write("org/kde/breeze/components/Battery.qml", "import QtQuick\nItem { width: 60; height: 30 }"));
        QVERIFY(write("assets/LockOsd.qml", "import QtQuick\nItem { objectName: 'onScreenDisplay' }"));
        QQmlEngine e;
        QStringList wrapperWarnings;
        connect(&e, &QQmlEngine::warnings, &e, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors) wrapperWarnings << error.toString();
        });
        e.addImportPath(tmp.path());
        Auth fake;
        QQmlEngine::setObjectOwnership(&fake, QQmlEngine::CppOwnership);
        e.rootContext()->setContextProperty("authenticator", &fake);
        e.rootContext()->setContextProperty("kscreenlocker_userName", "Test User");
        e.rootContext()->setContextProperty("kscreenlocker_userImage", "");
        e.rootContext()->setContextProperty("config", QVariantMap{{"showMediaControls",false}});
        QSignalSpy quit(&e, &QQmlEngine::quit);
        QQmlComponent c(&e, QUrl::fromLocalFile(QFileInfo(QStringLiteral(LOCK_VIEW)).absolutePath() + "/LockScreen.qml"));
        std::unique_ptr<QObject> entry(c.createWithInitialProperties({{"nativeAssets", QUrl::fromLocalFile(tmp.filePath("assets/"))}}));
        QVERIFY2(entry, qPrintable(c.errorString()));
        entry->setProperty("locked", true);
        entry->setProperty("viewVisible", true);
        QCOMPARE(fake.starts,1);
        auto *field=entry->findChild<QQuickItem*>("lockInput"); QVERIFY(field);
        fake.request();
        QVERIFY(field->isEnabled());
        QVERIFY(field->setProperty("text","synthetic"));
        auto *card=entry->findChild<QQuickItem*>("lockCard");
        QVERIFY(card);
        auto *button=entry->findChild<QQuickItem*>("unlockButton");
        QVERIFY(button);
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QCOMPARE(fake.responses,1);
        QCOMPARE(quit.size(),0);
        fake.accept(true);
        QCOMPARE(quit.size(),1);
        QVERIFY2(wrapperWarnings.isEmpty(),qPrintable(wrapperWarnings.join('\n')));
    }
    void darkPortuguese() {
        const auto oldPalette = QGuiApplication::palette();
        const auto oldLocale = QLocale();
        struct Restore {
            QPalette palette; QLocale locale;
            ~Restore() { QGuiApplication::setPalette(palette); QLocale::setDefault(locale); }
        } restore{oldPalette, oldLocale};
        QPalette palette = oldPalette;
        palette.setColor(QPalette::Window, QColor("#1b1c20"));
        palette.setColor(QPalette::WindowText, QColor("#f2f3f5"));
        palette.setColor(QPalette::Highlight, QColor("#255aa0"));
        palette.setColor(QPalette::HighlightedText, Qt::white);
        QGuiApplication::setPalette(palette);
        QLocale::setDefault(QLocale("pt_BR"));
        create(); auth->request();
        QVERIFY(root->property("pt").toBool());
        auto *card = root->findChild<QQuickItem*>("lockCard");
        QVERIFY(card);
        QVERIFY(card->property("color").value<QColor>().lightnessF() < 0.5);
        auth->reject();
        QVERIFY(root->property("message").toString().contains("Tente novamente"));
        if (qEnvironmentVariableIsSet("LOCK_PREVIEW_DARK")) {
            root->setProperty("canSwitchUser",true);
            root->setProperty("canShowKeyboard",true);
            root->setProperty("canChangeLayout",true);
            root->setProperty("layoutName","PT-BR");
            QTest::qWait(50);
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("LOCK_PREVIEW_DARK")));
        }
    }
    void responsive_data() {
        QTest::addColumn<int>("width"); QTest::addColumn<int>("height");
        QTest::newRow("small") << 320 << 240;
        QTest::newRow("laptop") << 1366 << 768;
        QTest::newRow("large") << 2560 << 1440;
    }
    void responsive() {
        QFETCH(int,width); QFETCH(int,height);
        create(true,width,height); auth->request();
        root->setProperty("canSuspend",true);
        root->setProperty("canHibernate",true);
        root->setProperty("canSwitchUser",true);
        root->setProperty("canChangeLayout",true);
        root->setProperty("layoutName","PT-BR");
        root->setProperty("canShowKeyboard",true);
        auto *card=root->findChild<QQuickItem*>("lockCard"); QVERIFY(card);
        QTRY_VERIFY(card->height()>100);
        QVERIFY(card->width()<=width);
        QVERIFY(card->x()>=0);
        QVERIFY(input->width()>0);
        QVERIFY(input->isVisible());
        if (width == 1366 && qEnvironmentVariableIsSet("LOCK_PREVIEW")) {
            QTest::qWait(50);
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("LOCK_PREVIEW")));
        }
    }
};
QTEST_MAIN(TestLockscreen)
#include "tst_lockscreen.moc"
