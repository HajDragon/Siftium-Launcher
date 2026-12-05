import QtQuick

// New instance, liquid glass: pick a source on the left (Vanilla or an
// import), choose what to install in the middle, name it at the bottom.
// `newInstance` is ui/NewInstanceBridge, which keeps Siftium's real New
// instance dialog alive but hidden and does the actual work.
Item {
    id: win

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property string sans: "Segoe UI Variable Text"
    readonly property string pixel: pixelLoader.status === FontLoader.Ready ? pixelLoader.font.family : sans
    FontLoader { id: pixelLoader; source: servers.pixelFont }

    readonly property bool vanilla: newInstance.kind === "vanilla"
    readonly property bool hasLoader: !newInstance.toggles.noneFilter && newInstance.toggles.noneFilter !== undefined

    // A small on/off switch for the filters.
    component Toggle: Rectangle {
        id: toggle
        property alias text: tlabel.text
        property bool on: false
        property bool radio: false
        signal flipped()
        height: 32; width: tlabel.implicitWidth + 28; radius: 16
        color: on ? Qt.rgba(0.2, 0.79, 0.75, 0.28) : Qt.alpha(theme.fg, thover.hovered ? 0.14 : 0.07)
        border.color: on ? win.teal : Qt.alpha(theme.fg, 0.22)
        Text {
            id: tlabel
            anchors.centerIn: parent
            color: toggle.on ? theme.text : win.lav
            font.family: win.sans; font.pixelSize: 13
        }
        HoverHandler { id: thover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: toggle.flipped() }
        Accessible.role: toggle.radio ? Accessible.RadioButton : Accessible.CheckBox
        Accessible.name: tlabel.text
        Accessible.checked: toggle.on
    }

    component TextBox: Rectangle {
        id: box
        property alias text: edit.text
        property string placeholder: ""
        signal edited(string value)
        signal accepted()
        height: 40; radius: 14
        color: Qt.alpha(theme.fg, edit.activeFocus ? 0.14 : 0.07)
        border.color: Qt.alpha(theme.fg, edit.activeFocus ? 0.45 : 0.18)
        TextInput {
            id: edit
            x: 14; width: parent.width - 28; anchors.verticalCenter: parent.verticalCenter
            color: theme.text; font.family: win.sans; font.pixelSize: 14
            selectByMouse: true; clip: true
            onTextEdited: box.edited(text)
            onAccepted: box.accepted()
            Text {
                visible: !parent.text && !parent.activeFocus
                text: box.placeholder; color: win.dim; font: parent.font
                width: parent.width; elide: Text.ElideRight
            }
        }
    }

    // One list of versions: name, then the other columns in dim text.
    component VersionList: Item {
        id: vl
        property var rows: []
        property int current: -1
        property string title: ""
        property string emptyText: ""
        signal picked(int row)
        Text {
            id: vtitle
            text: vl.title
            color: win.pink; font.family: win.pixel; font.pixelSize: 12; font.letterSpacing: 2
            visible: vl.title !== ""
        }
        ListView {
            id: list
            y: vtitle.visible ? vtitle.height + 8 : 0
            width: parent.width; height: parent.height - y
            clip: true
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds
            model: vl.rows
            currentIndex: vl.current
            onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool active: index === vl.current
                width: ListView.view.width; height: 38; radius: 12
                color: active ? Qt.alpha(theme.fg, 0.18) : Qt.alpha(theme.fg, rowHover.hovered ? 0.09 : 0.03)
                border.color: active ? Qt.alpha(theme.fg, 0.4) : "transparent"
                Text {
                    x: 14; anchors.verticalCenter: parent.verticalCenter
                    width: parent.width * 0.45; elide: Text.ElideRight
                    text: row.modelData.cols[0]
                    color: theme.text; font.family: win.sans; font.pixelSize: 14
                    font.weight: row.active ? Font.DemiBold : Font.Normal
                }
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 14
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width * 0.5 - 28; horizontalAlignment: Text.AlignRight; elide: Text.ElideRight
                    text: row.modelData.cols.slice(1).filter(c => c !== "").join("  ·  ")
                    color: win.dim; font.family: win.sans; font.pixelSize: 12
                }
                HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: vl.picked(row.index) }
                Accessible.role: Accessible.ListItem
                Accessible.name: row.modelData.cols[0]
            }
            Text {
                visible: vl.rows.length === 0
                anchors.centerIn: parent
                text: vl.emptyText
                color: win.dim; font.family: win.sans; font.pixelSize: 14
            }
        }
    }

    // ---------- name, group and icon (top, like the classic dialog) ----------
    Glass {
        id: top
        backdrop: sky
        x: 16; y: 16
        width: win.width - 32; height: 96
        radius: 28
        tint: Qt.rgba(0.10, 0.06, 0.18, 0.40)

        Rectangle {
            id: iconTile
            x: 22; anchors.verticalCenter: parent.verticalCenter
            width: 64; height: 64; radius: 18
            color: Qt.alpha(theme.fg, iconHover.hovered ? 0.16 : 0.08)
            border.color: Qt.alpha(theme.fg, 0.3)
            Image {
                anchors.centerIn: parent
                width: 48; height: 48
                source: "image://instanceicon/" + newInstance.iconKey
                sourceSize: Qt.size(96, 96)
                smooth: false
            }
            HoverHandler { id: iconHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: newInstance.pickIcon() }
            Accessible.role: Accessible.Button
            Accessible.name: "Choose icon"
        }
        Text {
            x: 102; y: 14
            text: "NAME"
            color: win.pink; font.family: win.pixel; font.pixelSize: 11; font.letterSpacing: 2
        }
        TextBox {
            id: nameBox
            x: 102; y: 36
            width: (top.width - 102 - 22 - 12) * 0.6
            placeholder: newInstance.placeholder !== "" ? newInstance.placeholder : "Instance name"
            onEdited: value => newInstance.setName(value)
            onAccepted: createButton.clicked()
        }
        Text {
            x: groupBox.x; y: 14
            text: "GROUP"
            color: win.pink; font.family: win.pixel; font.pixelSize: 11; font.letterSpacing: 2
        }
        TextBox {
            id: groupBox
            x: nameBox.x + nameBox.width + 12; y: 36
            width: top.width - x - 22
            placeholder: "No group"
            text: newInstance.group
            onEdited: value => newInstance.setGroup(value)
        }
    }

    // ---------- sources ----------
    Glass {
        id: sources
        backdrop: sky
        x: 16; y: top.y + top.height + 16
        width: 220; height: win.height - y - bottom.height - 32
        radius: 28
        tint: Qt.rgba(0.10, 0.06, 0.18, 0.30)
        Flickable {
            anchors.fill: parent
            anchors.margins: 12
            contentHeight: sourceColumn.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: sourceColumn
                width: parent.width
                spacing: 6
                Repeater {
                    model: newInstance.sources
                    delegate: Rectangle {
                        id: src
                        required property var modelData
                        readonly property bool active: newInstance.source === modelData.id
                        width: parent.width; height: 46; radius: 16
                        color: active ? Qt.alpha(theme.fg, 0.16) : Qt.alpha(theme.fg, srcHover.hovered ? 0.07 : 0)
                        border.color: active ? Qt.alpha(theme.fg, 0.32) : "transparent"
                        Text {
                            x: 16; anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 32; elide: Text.ElideRight
                            text: src.modelData.name
                            color: src.active ? theme.text : win.dim
                            font.family: win.sans; font.pixelSize: 14 + theme.menuBoost
                        }
                        HoverHandler { id: srcHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: newInstance.selectSource(src.modelData.id) }
                        Accessible.role: Accessible.PageTab
                        Accessible.name: src.modelData.name
                    }
                }
                Item { width: 1; height: 6 }
                PillButton { pixel: false; text: "Legacy FTB (classic)"; onClicked: newInstance.openClassic() }
            }
        }
    }

    // ---------- content ----------
    Glass {
        id: content
        backdrop: sky
        x: sources.x + sources.width + 16; y: sources.y
        width: win.width - x - 16; height: sources.height
        radius: 28
        tint: Qt.rgba(0.06, 0.04, 0.12, 0.40)

        // Vanilla
        Item {
            visible: win.vanilla
            anchors.fill: parent
            anchors.margins: 22

            Column {
                id: filters
                width: parent.width
                spacing: 10
                Flow {
                    width: parent.width; spacing: 8
                    Repeater {
                        model: [
                            { n: "releaseFilter", t: "Release" }, { n: "snapshotFilter", t: "Snapshot" },
                            { n: "oldSnapshotFilter", t: "Old snapshot" }, { n: "betaFilter", t: "Beta" },
                            { n: "alphaFilter", t: "Alpha" }, { n: "experimentsFilter", t: "Experiments" }
                        ]
                        delegate: Toggle {
                            required property var modelData
                            text: modelData.t
                            on: !!newInstance.toggles[modelData.n]
                            onFlipped: newInstance.setToggle(modelData.n, !on)
                        }
                    }
                }
                Flow {
                    width: parent.width; spacing: 8
                    Text {
                        height: 32; verticalAlignment: Text.AlignVCenter
                        text: "Loader"; color: win.dim; font.family: win.sans; font.pixelSize: 13
                    }
                    Repeater {
                        model: [
                            { n: "noneFilter", t: "None" }, { n: "forgeFilter", t: "Forge" },
                            { n: "neoForgeFilter", t: "NeoForge" }, { n: "fabricFilter", t: "Fabric" },
                            { n: "quiltFilter", t: "Quilt" }, { n: "liteLoaderFilter", t: "LiteLoader" }
                        ]
                        delegate: Toggle {
                            required property var modelData
                            radio: true
                            text: modelData.t
                            on: !!newInstance.toggles[modelData.n]
                            onFlipped: newInstance.setToggle(modelData.n, true)
                        }
                    }
                }
                Row {
                    spacing: 10
                    TextBox {
                        width: filters.width - 100
                        placeholder: "Search versions"
                        onEdited: value => newInstance.search(value)
                    }
                    PillButton { text: "REFRESH"; pixel: false; onClicked: newInstance.refreshVersions() }
                }
            }

            Row {
                x: 0; y: filters.height + 16
                width: parent.width; height: parent.height - y
                spacing: 16
                VersionList {
                    width: win.hasLoader ? (parent.width - 16) / 2 : parent.width
                    height: parent.height
                    title: "MINECRAFT"
                    rows: newInstance.rows
                    current: newInstance.currentRow
                    emptyText: "Loading versions…"
                    onPicked: row => newInstance.selectRow(row)
                }
                VersionList {
                    visible: win.hasLoader
                    width: (parent.width - 16) / 2
                    height: parent.height
                    title: "LOADER"
                    rows: newInstance.loaderRows
                    current: newInstance.loaderRow
                    emptyText: "No loader versions for this Minecraft version."
                    onPicked: row => newInstance.selectLoaderRow(row)
                }
            }
        }

        // Optimized: pick a Minecraft version and a loader, then tick the
        // performance mods to install (all on by default). Mods without a
        // build for that version are shown with a warning and cannot be ticked.
        Item {
            id: optimized
            visible: newInstance.kind === "optimized"
            anchors.fill: parent
            anchors.margins: 22
            readonly property color warn: "#ffd166"
            readonly property var missing: newInstance.perfMods.filter(m => !m.available)

            Column {
                id: optLeft
                width: (parent.width - 16) * 0.42; height: parent.height
                spacing: 12
                Text {
                    text: "LOADER"
                    color: win.pink; font.family: win.pixel; font.pixelSize: 12; font.letterSpacing: 2
                }
                Row {
                    spacing: 8
                    Toggle { radio: true; text: "Fabric"; on: newInstance.perfLoader === "fabric"; onFlipped: newInstance.setPerfLoader("fabric") }
                    Toggle { radio: true; text: "Forge"; on: newInstance.perfLoader === "forge"; onFlipped: newInstance.setPerfLoader("forge") }
                    Toggle { radio: true; text: "NeoForge"; on: newInstance.perfLoader === "neoforge"; onFlipped: newInstance.setPerfLoader("neoforge") }
                }
                VersionList {
                    width: parent.width; height: parent.height - y
                    title: "MINECRAFT VERSION"
                    rows: newInstance.rows
                    current: newInstance.currentRow
                    emptyText: "Loading versions…"
                    onPicked: row => newInstance.selectRow(row)
                }
            }

            Column {
                x: optLeft.width + 16
                width: parent.width - x; height: parent.height
                spacing: 10
                Item {
                    width: parent.width; height: resetLink.implicitHeight
                    Text {
                        text: "OPTIMIZATION MODS"
                        color: win.pink; font.family: win.pixel; font.pixelSize: 12; font.letterSpacing: 2
                    }
                    Text {
                        id: resetLink
                        anchors.right: parent.right
                        text: "Reset list"
                        color: resetHover.hovered ? theme.text : win.dim
                        font.family: win.sans; font.pixelSize: 12; font.underline: true
                        HoverHandler { id: resetHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: newInstance.resetPerfMods() }
                        Accessible.role: Accessible.Button
                        Accessible.name: "Reset the mod list to the built-in one"
                    }
                }
                Row {
                    spacing: 10
                    TextBox {
                        id: addBox
                        width: optimized.width - optLeft.width - 16 - 100
                        placeholder: "Add a mod: search Modrinth"
                        onAccepted: newInstance.searchPerfMods(text)
                    }
                    PillButton { text: "SEARCH"; pixel: false; onClicked: newInstance.searchPerfMods(addBox.text) }
                }
                Column {
                    visible: newInstance.perfHits.length > 0 || newInstance.perfSearching
                    width: parent.width
                    spacing: 4
                    Text {
                        visible: newInstance.perfSearching
                        text: "Searching Modrinth…"
                        color: win.dim; font.family: win.sans; font.pixelSize: 12
                    }
                    Repeater {
                        model: newInstance.perfHits
                        delegate: Rectangle {
                            id: hit
                            required property var modelData
                            width: parent.width; height: 40; radius: 12
                            color: Qt.rgba(0.2, 0.79, 0.75, hitHover.hovered && !modelData.have ? 0.26 : 0.14)
                            border.color: Qt.rgba(0.2, 0.79, 0.75, 0.5)
                            Text {
                                x: 12; width: parent.width - 100; anchors.verticalCenter: parent.verticalCenter
                                elide: Text.ElideRight
                                text: hit.modelData.name + "  ·  " + hit.modelData.about
                                color: theme.text; font.family: win.sans; font.pixelSize: 13
                            }
                            Text {
                                anchors.right: parent.right; anchors.rightMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                                text: hit.modelData.have ? "In the list" : "+ Add"
                                color: win.tealLight; font.family: win.sans; font.pixelSize: 13; font.weight: Font.DemiBold
                            }
                            HoverHandler { id: hitHover; cursorShape: hit.modelData.have ? Qt.ArrowCursor : Qt.PointingHandCursor }
                            TapHandler {
                                enabled: !hit.modelData.have
                                onTapped: newInstance.addPerfMod(hit.modelData.slug, hit.modelData.name, hit.modelData.about)
                            }
                            Accessible.role: Accessible.Button
                            Accessible.name: "Add " + hit.modelData.name
                        }
                    }
                }
                Text {
                    visible: !newInstance.perfLoading && optimized.missing.length > 0 && newInstance.perfError === ""
                    width: parent.width; wrapMode: Text.Wrap
                    text: "⚠ " + optimized.missing.length + " of " + newInstance.perfMods.length
                          + " mods are not available for this Minecraft version and loader."
                    color: optimized.warn; font.family: win.sans; font.pixelSize: 13
                }
                Text {
                    visible: newInstance.perfError !== ""
                    width: parent.width; wrapMode: Text.Wrap
                    text: "⚠ " + newInstance.perfError
                    color: optimized.warn; font.family: win.sans; font.pixelSize: 13
                }
                ListView {
                    id: modList
                    width: parent.width; height: parent.height - y
                    clip: true; spacing: 6
                    boundsBehavior: Flickable.StopAtBounds
                    model: newInstance.perfMods
                    delegate: Rectangle {
                        id: mod
                        required property var modelData
                        width: ListView.view.width; height: 58; radius: 14
                        color: Qt.alpha(theme.fg, modHover.hovered && modelData.available ? 0.10 : 0.04)
                        border.color: modelData.available ? Qt.alpha(theme.fg, 0.12) : Qt.rgba(1, 0.82, 0.4, 0.35)
                        Rectangle {
                            id: box
                            x: 14; anchors.verticalCenter: parent.verticalCenter
                            width: 22; height: 22; radius: 7
                            color: mod.modelData.checked ? Qt.alpha(theme.fg, 0.30) : Qt.alpha(theme.fg, 0.06)
                            border.color: Qt.alpha(theme.fg, mod.modelData.available ? 0.5 : 0.2)
                            opacity: mod.modelData.available ? 1 : 0.4
                            Text {
                                anchors.centerIn: parent; visible: mod.modelData.checked
                                text: "✓"; color: "white"; font.pixelSize: 15; font.bold: true
                            }
                        }
                        Column {
                            x: 50; width: parent.width - 100
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Text {
                                width: parent.width; elide: Text.ElideRight
                                text: mod.modelData.name + (mod.modelData.available ? "  ·  " + mod.modelData.version : "")
                                color: theme.text; opacity: mod.modelData.available ? 1 : 0.55
                                font.family: win.sans; font.pixelSize: 14; font.weight: Font.DemiBold
                            }
                            Text {
                                width: parent.width; elide: Text.ElideRight
                                text: mod.modelData.available ? mod.modelData.about
                                      : "⚠ Not available for this version, it will not be installed"
                                color: mod.modelData.available ? win.dim : optimized.warn
                                font.family: win.sans; font.pixelSize: 12
                            }
                        }
                        HoverHandler { id: modHover; cursorShape: mod.modelData.available ? Qt.PointingHandCursor : Qt.ArrowCursor }
                        TapHandler {
                            enabled: mod.modelData.available
                            onTapped: if (!removeHover.hovered) newInstance.setPerfMod(mod.modelData.slug, !mod.modelData.checked)
                        }
                        Rectangle {
                            id: removeBtn
                            anchors.right: parent.right; anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            width: 26; height: 26; radius: 13
                            color: Qt.alpha(theme.fg, removeHover.hovered ? 0.22 : 0.06)
                            Text { anchors.centerIn: parent; text: "✕"; color: "white"; font.pixelSize: 12 }
                            HoverHandler { id: removeHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: newInstance.removePerfMod(mod.modelData.slug) }
                            Accessible.role: Accessible.Button
                            Accessible.name: "Remove " + mod.modelData.name
                        }
                        Accessible.role: Accessible.CheckBox
                        Accessible.name: mod.modelData.name
                        Accessible.checked: mod.modelData.checked
                    }
                    Text {
                        visible: newInstance.perfLoading
                        anchors.centerIn: parent
                        text: "Checking Modrinth for this version…"
                        color: win.dim; font.family: win.sans; font.pixelSize: 14
                    }
                }
            }
        }

        // A platform's modpacks (CurseForge, Modrinth, FTB, ATLauncher, Technic)
        Item {
            visible: newInstance.kind === "pack"
            anchors.fill: parent
            anchors.margins: 22

            Row {
                id: packSearch
                spacing: 10
                TextBox {
                    id: packSearchBox
                    width: content.width - 44 - 120
                    placeholder: "Search modpacks"
                    onAccepted: newInstance.searchPacks(text)
                    onEdited: value => { if (newInstance.source === "ftb" || newInstance.source === "atl") newInstance.searchPacks(value) }
                }
                PillButton { text: "SEARCH"; pixel: false; onClicked: newInstance.searchPacks(packSearchBox.text) }
            }
            Flow {
                id: packSort
                y: packSearch.height + 10
                width: parent.width; spacing: 8
                Repeater {
                    model: newInstance.sortOptions
                    delegate: Toggle {
                        required property string modelData
                        required property int index
                        radio: true
                        text: modelData
                        on: newInstance.sortIndex === index
                        onFlipped: newInstance.setSort(index)
                    }
                }
            }
            Row {
                y: packSort.y + packSort.height + 14
                width: parent.width; height: parent.height - y
                spacing: 16

                ListView {
                    id: packList
                    width: (parent.width - 16) * 0.46; height: parent.height
                    clip: true; spacing: 6
                    boundsBehavior: Flickable.StopAtBounds
                    model: newInstance.packs
                    currentIndex: newInstance.packRow
                    delegate: Rectangle {
                        id: pack
                        required property var modelData
                        required property int index
                        readonly property bool active: index === newInstance.packRow
                        width: ListView.view.width; height: 68; radius: 16
                        color: active ? Qt.alpha(theme.fg, 0.18) : Qt.alpha(theme.fg, packHover.hovered ? 0.09 : 0.03)
                        border.color: active ? Qt.alpha(theme.fg, 0.4) : "transparent"
                        Image {
                            x: 10; anchors.verticalCenter: parent.verticalCenter
                            width: 48; height: 48
                            source: "image://packlogo/" + pack.index + "/" + newInstance.logoRev
                            sourceSize: Qt.size(96, 96)
                            asynchronous: false
                            fillMode: Image.PreserveAspectFit
                        }
                        Text {
                            x: 68; y: 12; width: parent.width - 80; elide: Text.ElideRight
                            text: pack.modelData.name
                            color: theme.text; font.family: win.sans; font.pixelSize: 14; font.weight: Font.DemiBold
                        }
                        Text {
                            x: 68; y: 34; width: parent.width - 80; height: 28
                            wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
                            text: pack.modelData.summary.replace(/<[^>]*>/g, " ")
                            color: win.dim; font.family: win.sans; font.pixelSize: 12
                        }
                        HoverHandler { id: packHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: newInstance.selectPack(pack.index) }
                        Accessible.role: Accessible.ListItem
                        Accessible.name: pack.modelData.name
                    }
                    Text {
                        visible: newInstance.packs.length === 0
                        anchors.centerIn: parent
                        text: "Loading modpacks…"
                        color: win.dim; font.family: win.sans; font.pixelSize: 14
                    }
                }

                Column {
                    width: (parent.width - 16) * 0.54; height: parent.height
                    spacing: 12
                    Flickable {
                        width: parent.width; height: (parent.height - 12) * 0.55
                        contentHeight: descriptionText.height
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        Text {
                            id: descriptionText
                            width: parent.width
                            wrapMode: Text.Wrap
                            textFormat: Text.RichText
                            text: newInstance.description
                            color: win.lav; font.family: win.sans; font.pixelSize: 13
                            linkColor: win.tealLight
                            onLinkActivated: link => Qt.openUrlExternally(link)
                        }
                    }
                    VersionList {
                        width: parent.width; height: (parent.height - 12) * 0.45
                        title: "VERSION"
                        rows: newInstance.versionOptions.map(v => ({ cols: [v] }))
                        current: newInstance.versionIndex
                        emptyText: "Select a modpack."
                        onPicked: row => newInstance.setVersion(row)
                    }
                }
            }
        }

        // Import
        Column {
            visible: newInstance.kind === "import"
            x: 22; y: 22
            width: parent.width - 44
            spacing: 14
            Text {
                text: "IMPORT"
                color: win.pink; font.family: win.pixel; font.pixelSize: 12; font.letterSpacing: 2
            }
            Text {
                width: parent.width; wrapMode: Text.Wrap
                text: "Paste a link to a modpack (CurseForge, Modrinth, Technic or a direct zip) or choose a .zip / .mrpack file."
                color: win.lav; font.family: win.sans; font.pixelSize: 14
            }
            Row {
                spacing: 10
                TextBox {
                    id: importBox
                    width: content.width - 44 - 120
                    placeholder: "https://… or a file path"
                    text: newInstance.importText
                    onEdited: value => newInstance.setImportText(value)
                }
                PillButton { text: "BROWSE"; pixel: false; onClicked: newInstance.browseImport() }
            }
            Text {
                visible: newInstance.canCreate
                text: "Ready: " + newInstance.placeholder
                color: win.tealLight; font.family: win.sans; font.pixelSize: 14
            }
        }
    }

    // ---------- buttons (bottom, like the classic dialog) ----------
    Glass {
        id: bottom
        backdrop: sky
        x: 16; y: win.height - height - 16
        width: win.width - 32; height: 72
        radius: 28
        tint: Qt.rgba(0.10, 0.06, 0.18, 0.40)

        Text {
            x: 28; anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 320; elide: Text.ElideRight
            text: newInstance.canCreate ? "Ready to create: " + (nameBox.text !== "" ? nameBox.text : newInstance.placeholder)
                                        : "Choose what to install."
            color: newInstance.canCreate ? win.tealLight : win.dim
            font.family: win.sans; font.pixelSize: 14
        }
        Row {
            anchors.right: parent.right; anchors.rightMargin: 22
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            PillButton { text: "CANCEL"; onClicked: newInstance.close() }
            PillButton {
                id: createButton
                accent: true
                enabled: newInstance.canCreate
                text: "CREATE"
                onClicked: newInstance.create()
            }
        }
    }
}
