import QtQuick
import "../perspicio-login" as Theme
Item {
    width: 1366
    height: 768
    property alias sddm: fakeSddm
    property alias sessionModel: fakeSessions
    property alias userModel: fakeUser
    property alias keyboard: fakeKeyboard
    property var config: ({background:""})
    QtObject {
        id: fakeSddm
        property bool canPowerOff: true
        property bool canReboot: true
        property bool canSuspend: true
        property bool canHibernate: false
        property int calls: 0
        property int index: -1
        property string lastUser: ""
        property string lastPassword: ""
        signal loginFailed()
        signal loginSucceeded()
        function login(user, pass, session) {
            calls++
            lastUser = user
            lastPassword = pass
            index = session
        }
        function powerOff() {}
        function reboot() {}
        function suspend() {}
        function hibernate() {}
    }
    ListModel {
        id: fakeSessions
        property int lastIndex: 1
        ListElement { name: "KDE Plasma" }
        ListElement { name: "Perspicio Shell" }
    }
    QtObject { id: fakeUser; property string lastUser: "test" }
    QtObject { id: fakeKeyboard; property bool capsLock: false }
    Theme.Main { id: login; anchors.fill: parent }
    function childByName(node, name) {
        if (node.objectName === name) return node
        for (let i=0;i<node.children.length;i++) {
            const result=childByName(node.children[i],name)
            if (result) return result
        }
        return null
    }
    Timer {
        interval: 250
        running: true
        onTriggered: {
            const pass=childByName(login,"loginPassword")
            const session=childByName(login,"loginSession")
            if (!pass || !session || session.currentIndex!==1) {
                console.error("FAIL default session", session ? session.currentIndex : "missing")
                return
            }
            pass.text="dummy"
            login.submit()
            login.submit()
            if (fakeSddm.calls!==1 || fakeSddm.lastUser!=="test" || fakeSddm.index!==1 ||
                    fakeSddm.lastPassword!=="dummy" || pass.text!=="") {
                console.error("FAIL first request")
                return
            }
            fakeSddm.loginFailed()
            session.popup.open(); session.popup.close()
            session.currentIndex=0
            pass.text="second"
            login.submit()
            if (fakeSddm.calls!==2 || fakeSddm.index!==0 || pass.text!=="") {
                console.error("FAIL session choice")
                return
            }
            fakeSddm.loginSucceeded()
            console.log("SMOKE_PASS login selection, duplicate, failure and clearing")
        }
    }
}
