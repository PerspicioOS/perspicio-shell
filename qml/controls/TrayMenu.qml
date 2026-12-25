// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI
import PerspicioShell

// Menu de um ícone da bandeja: os itens vêm do outro programa e são desenhados com o GlassMenu.
// Criado só ao abrir e descartado ao fechar.
Item {
    id: root

    required property Item anchorItem
    required property string service
    required property string path
    property var menu: null

    function open() {
        if (menu)
            menu.close()
        else
            source.load(service, path)
    }

    function fill(target, items) {
        for (const entry of items) {
            if (entry.separator) {
                target.addItem(separatorComponent.createObject(target.contentItem))
            } else if (entry.children.length > 0) {
                const sub = menuComponent.createObject(target, { title: entry.text, enabled: entry.enabled })
                fill(sub, entry.children)
                target.addMenu(sub)
            } else {
                target.addItem(itemComponent.createObject(target.contentItem, { text: entry.text, enabled: entry.enabled, entryId: entry.id }))
            }
        }
    }

    DBusMenu {
        id: source
        onReady: items => {
            if (items.length === 0 || root.menu)
                return
            root.menu = menuComponent.createObject(root.anchorItem)
            root.fill(root.menu, items)
            root.menu.closed.connect(() => { root.menu.destroy(); root.menu = null })
            root.menu.popup(root.anchorItem, 0, root.anchorItem.height + 4)
        }
    }
    Component { id: menuComponent; GlassMenu { popupType: Popup.Window } }
    Component { id: separatorComponent; GlassMenuSeparator {} }
    Component {
        id: itemComponent
        GlassMenuItem {
            property int entryId
            onTriggered: source.trigger(entryId)
        }
    }
}
