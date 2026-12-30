import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    objectName: "aiQueryModalOverlay"
    anchors.fill: parent
    color: win.scrimColor
    z: 92

    signal closeRequested()

    property bool showSettings: false
    property bool showSchema: false
    property bool copiedFlash: false
    property string schemaText: ""

    function openDialog() {
        schemaText = backend.aiSchemaPreview()
        backend.refreshAiModels()
        showSettings = (backend.aiMode === "local" && (backend.aiModelPath === "" || !backend.aiLlamaAvailable))
        promptInput.forceActiveFocus()
        promptInput.selectAll()
    }

    function submitPrompt() {
        if (backend.aiBusy)
            return
        const q = promptInput.text.trim()
        if (q.length === 0)
            return
        backend.runAiPrompt(q)
    }

    function runManualSql() {
        if (backend.aiBusy)
            return
        const sql = sqlEditor.text.trim()
        if (sql.length === 0)
            return
        backend.runAiSql(sql)
    }

    readonly property int recordIndexColumn: {
        const cols = backend.aiResultColumns
        for (let i = 0; i < cols.length; ++i) {
            if (String(cols[i]).toLowerCase() === "record_index")
                return i
        }
        return -1
    }

    function columnWidthFor(colIndex) {
        const cols = backend.aiResultColumns
        if (colIndex < 0 || colIndex >= cols.length)
            return 120
        const header = String(cols[colIndex])
        if (header.toLowerCase() === "record_index")
            return 96
        let maxChars = header.length
        const rows = backend.aiResultRows
        const checkLimit = Math.min(rows.length, 40)
        for (let r = 0; r < checkLimit; ++r) {
            const row = rows[r]
            if (row && colIndex < row.length)
                maxChars = Math.max(maxChars, String(row[colIndex]).length)
        }
        return Math.max(100, Math.min(280, maxChars * 8 + 28))
    }

    readonly property int totalTableWidth: {
        const cols = backend.aiResultColumns
        let w = 0
        for (let i = 0; i < cols.length; ++i)
            w += columnWidthFor(i)
        return Math.max(w, resultsFlick.width)
    }

    Connections {
        target: backend
        function onAiChanged() {
            if (sqlEditor.text !== backend.aiGeneratedSql && !sqlEditor.activeFocus)
                sqlEditor.text = backend.aiGeneratedSql
            else if (sqlEditor.text === "" && backend.aiGeneratedSql !== "")
                sqlEditor.text = backend.aiGeneratedSql
            if (root.visible && root.showSchema)
                root.schemaText = backend.aiSchemaPreview()
        }
        function onCurrentTableChanged() {
            if (root.visible)
                root.schemaText = backend.aiSchemaPreview()
            sqlEditor.text = backend.aiGeneratedSql
        }
    }

    Timer {
        id: copiedTimer
        interval: 1500
        onTriggered: root.copiedFlash = false
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        onClicked: {
            if (!backend.aiBusy)
                root.closeRequested()
        }
    }

    DialogPanel {
        id: aiPanel
        objectName: "aiQueryPanel"
        anchors.centerIn: parent
        width: Math.min(920, parent.width - 48)
        height: Math.min(660, parent.height - 48)

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            preventStealing: true
            onPressed: (mouse) => { mouse.accepted = true }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 12

            // Header bar
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Label {
                    text: qsTr("Ask AI (Text-to-SQL)")
                    color: win.textPrimary
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                }

                Rectangle {
                    visible: backend.currentTableName !== ""
                    Layout.preferredHeight: 24
                    Layout.preferredWidth: Math.min(180, activeTblLbl.implicitWidth + 16)
                    radius: Math.min(4, theme.radius)
                    color: win.surfaceSelected
                    border.width: 1
                    border.color: theme.accent

                    Label {
                        id: activeTblLbl
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: Text.AlignHCenter
                        text: backend.currentTableName
                        color: win.textPrimary
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                }

                // Active model / server pill
                Rectangle {
                    Layout.preferredHeight: 24
                    Layout.preferredWidth: Math.min(260, modelStatusRow.implicitWidth + 16)
                    radius: Math.min(4, theme.radius)
                    color: win.surfaceButton
                    border.width: 1
                    border.color: backend.aiServerRunning ? win.successBorder : win.borderDefault

                    RowLayout {
                        id: modelStatusRow
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 6

                        Rectangle {
                            Layout.preferredWidth: 7
                            Layout.preferredHeight: 7
                            radius: 4
                            color: backend.aiServerRunning
                                ? theme.colors.green
                                : (backend.aiMode === "server" || (backend.aiModelPath !== "" && backend.aiLlamaAvailable))
                                    ? theme.accent
                                    : theme.colors.red
                        }

                        Label {
                            Layout.fillWidth: true
                            text: backend.aiMode === "server"
                                ? backend.aiServerUrl
                                : (backend.aiModelName !== "" ? backend.aiModelName : qsTr("No model selected"))
                            color: win.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                        }
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.showSettings = !root.showSettings }
                }

                Item { Layout.fillWidth: true }

                // Scope toggle: Current table only (default, faster & focused) vs All tables (cross-table JOINs)
                Rectangle {
                    objectName: "aiAllTablesToggleBtn"
                    visible: backend.tableCount > 1
                    Layout.preferredHeight: 28
                    Layout.preferredWidth: allTablesLbl.implicitWidth + 16
                    radius: Math.min(4, theme.radius)
                    color: backend.aiAllTables ? win.surfaceSelected : (allTablesHover.hovered ? win.surfaceButtonHover : win.surfaceButton)
                    border.width: 1
                    border.color: backend.aiAllTables ? theme.accent : win.borderDefault

                    Label {
                        id: allTablesLbl
                        anchors.centerIn: parent
                        text: backend.aiAllTables ? qsTr("All tables") : qsTr("This table")
                        color: backend.aiAllTables ? win.textPrimary : win.textSecondary
                        font.pixelSize: 11
                        font.weight: backend.aiAllTables ? Font.DemiBold : Font.Normal
                    }
                    HoverHandler { id: allTablesHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: backend.aiAllTables = !backend.aiAllTables }
                }

                // Schema toggle
                Rectangle {
                    objectName: "aiSchemaToggleBtn"
                    Layout.preferredHeight: 28
                    Layout.preferredWidth: schemaToggleLbl.implicitWidth + 16
                    radius: Math.min(4, theme.radius)
                    color: root.showSchema ? win.surfaceSelected : (schemaToggleHover.hovered ? win.surfaceButtonHover : win.surfaceButton)
                    border.width: 1
                    border.color: root.showSchema ? theme.accent : win.borderDefault

                    Label {
                        id: schemaToggleLbl
                        anchors.centerIn: parent
                        text: qsTr("Schema")
                        color: root.showSchema ? win.textPrimary : win.textSecondary
                        font.pixelSize: 11
                        font.weight: root.showSchema ? Font.DemiBold : Font.Normal
                    }
                    HoverHandler { id: schemaToggleHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: {
                            root.schemaText = backend.aiSchemaPreview()
                            root.showSchema = !root.showSchema
                        }
                    }
                }

                // Model settings toggle
                Rectangle {
                    objectName: "aiSettingsToggleBtn"
                    Layout.preferredHeight: 28
                    Layout.preferredWidth: settingsToggleLbl.implicitWidth + 16
                    radius: Math.min(4, theme.radius)
                    color: root.showSettings ? win.surfaceSelected : (settingsToggleHover.hovered ? win.surfaceButtonHover : win.surfaceButton)
                    border.width: 1
                    border.color: root.showSettings ? theme.accent : win.borderDefault

                    Label {
                        id: settingsToggleLbl
                        anchors.centerIn: parent
                        text: qsTr("Model settings")
                        color: root.showSettings ? win.textPrimary : win.textSecondary
                        font.pixelSize: 11
                        font.weight: root.showSettings ? Font.DemiBold : Font.Normal
                    }
                    HoverHandler { id: settingsToggleHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.showSettings = !root.showSettings }
                }

                // Close icon button
                Rectangle {
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    radius: Math.min(4, theme.radius)
                    color: closeAiHover.hovered ? win.surfaceButtonHover : "transparent"

                    Label {
                        anchors.centerIn: parent
                        text: "×"
                        color: win.textMuted
                        font.pixelSize: 17
                        font.weight: Font.Bold
                    }
                    HoverHandler { id: closeAiHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.closeRequested() }
                }
            }

            // Collapsible Model Settings Panel
            Rectangle {
                id: aiSettingsBox
                objectName: "aiSettingsBox"
                visible: root.showSettings
                Layout.fillWidth: true
                Layout.preferredHeight: aiSettingsCol.implicitHeight + 20
                radius: Math.min(4, theme.radius)
                color: win.surfaceAlt
                border.width: 1
                border.color: win.borderDefault

                ColumnLayout {
                    id: aiSettingsCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Engine:")
                            color: win.textMuted
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }

                        Repeater {
                            model: [
                                { code: "local", label: qsTr("Local GGUF (llama.cpp)") },
                                { code: "server", label: qsTr("External llama-server") }
                            ]

                            Rectangle {
                                required property var modelData
                                objectName: "aiMode_" + modelData.code
                                Layout.preferredHeight: 26
                                Layout.preferredWidth: modeLbl.implicitWidth + 16
                                radius: Math.min(4, theme.radius)
                                readonly property bool active: backend.aiMode === modelData.code
                                color: active ? theme.accent : win.surfaceButton
                                border.width: 1
                                border.color: active ? theme.accent : win.borderDefault

                                Label {
                                    id: modeLbl
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: parent.active ? theme.accentForeground : win.textPrimary
                                    font.pixelSize: 11
                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                }
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: backend.aiMode = modelData.code }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Rectangle {
                            visible: backend.aiServerRunning
                            Layout.preferredHeight: 26
                            Layout.preferredWidth: stopSrvLbl.implicitWidth + 14
                            radius: Math.min(4, theme.radius)
                            color: stopSrvHover.hovered ? win.dangerBgHover : win.dangerBg
                            border.width: 1
                            border.color: win.dangerBorder

                            Label {
                                id: stopSrvLbl
                                anchors.centerIn: parent
                                text: qsTr("Stop model")
                                color: win.dangerText
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                            }
                            HoverHandler { id: stopSrvHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: backend.stopAiServer() }
                        }
                    }

                    // Local GGUF settings
                    ColumnLayout {
                        visible: backend.aiMode === "local"
                        Layout.fillWidth: true
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Label {
                                text: qsTr("Model file:")
                                color: win.textMuted
                                font.pixelSize: 12
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                radius: Math.min(4, theme.radius)
                                color: win.surfaceInput
                                border.width: 1
                                border.color: win.borderDefault

                                Label {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    verticalAlignment: Text.AlignVCenter
                                    text: backend.aiModelPath !== ""
                                        ? backend.aiModelPath.replace(/^\/home\/[^\/]+/, "~")
                                        : qsTr("No .gguf model chosen yet")
                                    color: backend.aiModelPath !== "" ? win.textPrimary : win.textSubtle
                                    font.pixelSize: 11
                                    elide: Text.ElideMiddle
                                }
                            }

                            Rectangle {
                                objectName: "aiChooseModelBtn"
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: chooseMdlLbl.implicitWidth + 16
                                radius: Math.min(4, theme.radius)
                                color: chooseMdlHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: win.borderDefault

                                Label {
                                    id: chooseMdlLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Choose .gguf…")
                                    color: win.textPrimary
                                    font.pixelSize: 11
                                }
                                HoverHandler { id: chooseMdlHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: backend.pickAiModelDialog() }
                            }
                        }

                        // Discovered local models chips
                        Flow {
                            visible: backend.aiAvailableModels.length > 0
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: backend.aiAvailableModels

                                Rectangle {
                                    required property string modelData
                                    readonly property bool selected: backend.aiModelPath === modelData
                                    readonly property string shortName: {
                                        const idx = modelData.lastIndexOf("/")
                                        return idx >= 0 ? modelData.slice(idx + 1) : modelData
                                    }
                                    height: 24
                                    width: Math.min(340, discLbl.implicitWidth + 14)
                                    radius: Math.min(4, theme.radius)
                                    color: selected ? win.surfaceSelected : win.surfaceCard
                                    border.width: 1
                                    border.color: selected ? theme.accent : win.borderDefault

                                    Label {
                                        id: discLbl
                                        anchors.fill: parent
                                        anchors.leftMargin: 7
                                        anchors.rightMargin: 7
                                        verticalAlignment: Text.AlignVCenter
                                        text: parent.shortName
                                        color: parent.selected ? theme.accent : win.textSecondary
                                        font.pixelSize: 11
                                        elide: Text.ElideMiddle
                                    }
                                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                                    TapHandler { onTapped: backend.aiModelPath = modelData }
                                }
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            text: backend.aiLlamaAvailable
                                ? qsTr("Using llama.cpp: %1").arg(backend.aiLlamaBinary.replace(/^\/home\/[^\/]+/, "~"))
                                : qsTr("llama-server / llama-cli not found in PATH. Install llama-cpp or switch to External llama-server.")
                            color: backend.aiLlamaAvailable ? win.textMuted : win.dangerText
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }
                    }

                    // External server settings
                    RowLayout {
                        visible: backend.aiMode === "server"
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Server URL:")
                            color: win.textMuted
                            font.pixelSize: 12
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            radius: Math.min(4, theme.radius)
                            color: win.surfaceInput
                            border.width: serverUrlInput.activeFocus ? 2 : 1
                            border.color: serverUrlInput.activeFocus ? theme.accent : win.borderDefault

                            TextInput {
                                id: serverUrlInput
                                objectName: "aiServerUrlInput"
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                verticalAlignment: TextInput.AlignVCenter
                                color: win.textPrimary
                                font.pixelSize: 12
                                selectByMouse: true
                                clip: true
                                text: backend.aiServerUrl
                                onEditingFinished: backend.aiServerUrl = text
                            }
                        }
                    }
                }
            }

            // Collapsible Schema Preview Panel
            Rectangle {
                visible: root.showSchema
                Layout.fillWidth: true
                Layout.preferredHeight: 120
                radius: Math.min(4, theme.radius)
                color: win.surfaceAlt
                border.width: 1
                border.color: win.borderDefault

                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true

                    TextArea {
                        readOnly: true
                        selectByMouse: true
                        text: root.schemaText
                        color: win.textSecondary
                        font.family: "monospace"
                        font.pixelSize: 11
                        background: Item {}
                    }
                }
            }

            // Natural-language Prompt Input Row
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40
                    radius: Math.min(4, theme.radius)
                    color: win.surfaceInput
                    border.width: promptInput.activeFocus ? 2 : 1
                    border.color: promptInput.activeFocus ? theme.accent : win.borderDefault

                    TextInput {
                        id: promptInput
                        objectName: "aiPromptInput"
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        verticalAlignment: TextInput.AlignVCenter
                        color: win.textPrimary
                        font.pixelSize: 13
                        selectByMouse: true
                        clip: true
                        enabled: !backend.aiBusy
                        onAccepted: root.submitPrompt()

                        Label {
                            visible: promptInput.text.length === 0
                            anchors.fill: parent
                            verticalAlignment: Text.AlignVCenter
                            text: qsTr("Ask a question about your records… (e.g. items over 500 euros sorted by price)")
                            color: win.textSubtle
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                }

                DialogButton {
                    id: askBtn
                    objectName: "aiAskBtn"
                    primary: !backend.aiBusy
                    text: backend.aiBusy ? qsTr("Cancel") : qsTr("Ask")
                    onClicked: {
                        if (backend.aiBusy)
                            backend.cancelAiQuery()
                        else
                            root.submitPrompt()
                    }
                }
            }

            // Busy progress strip
            RowLayout {
                visible: backend.aiBusy
                Layout.fillWidth: true
                spacing: 10

                ProgressBar {
                    Layout.preferredWidth: 120
                    indeterminate: true
                    Material.accent: theme.accent
                }

                Label {
                    Layout.fillWidth: true
                    text: backend.aiStatusMessage !== "" ? backend.aiStatusMessage : qsTr("Thinking…")
                    color: win.textSecondary
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }

            // Editable SQL Preview Section
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: qsTr("SQL query")
                        color: win.textMuted
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }

                    Label {
                        text: qsTr("(read-only · editable)")
                        color: win.textSubtle
                        font.pixelSize: 11
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        visible: sqlEditor.text.trim().length > 0
                        Layout.preferredHeight: 26
                        Layout.preferredWidth: copySqlLbl.implicitWidth + 14
                        radius: Math.min(4, theme.radius)
                        color: copySqlHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                        border.width: 1
                        border.color: win.borderDefault

                        Label {
                            id: copySqlLbl
                            anchors.centerIn: parent
                            text: root.copiedFlash ? qsTr("Copied") : qsTr("Copy SQL")
                            color: root.copiedFlash ? theme.accent : win.textSecondary
                            font.pixelSize: 11
                        }
                        HoverHandler { id: copySqlHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: {
                                backend.copyToClipboard(sqlEditor.text)
                                root.copiedFlash = true
                                copiedTimer.restart()
                            }
                        }
                    }

                    Rectangle {
                        objectName: "aiRunSqlBtn"
                        Layout.preferredHeight: 26
                        Layout.preferredWidth: runSqlLbl.implicitWidth + 16
                        radius: Math.min(4, theme.radius)
                        color: runSqlHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                        border.width: 1
                        border.color: sqlEditor.text.trim().length > 0 ? theme.accent : win.borderDefault
                        opacity: (sqlEditor.text.trim().length > 0 && !backend.aiBusy) ? 1.0 : 0.45

                        Label {
                            id: runSqlLbl
                            anchors.centerIn: parent
                            text: qsTr("Run SQL")
                            color: win.textPrimary
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }
                        HoverHandler { id: runSqlHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: root.runManualSql() }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 74
                    radius: Math.min(4, theme.radius)
                    color: win.surfaceInput
                    border.width: sqlEditor.activeFocus ? 2 : 1
                    border.color: sqlEditor.activeFocus ? theme.accent : win.borderDefault

                    ScrollView {
                        id: sqlScroll
                        anchors.fill: parent
                        anchors.margins: 6
                        clip: true
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        TextEdit {
                            id: sqlEditor
                            objectName: "aiSqlEditor"
                            width: sqlScroll.availableWidth
                            color: win.textPrimary
                            selectionColor: theme.accent
                            selectedTextColor: theme.accentForeground
                            font.family: "monospace"
                            font.pixelSize: 12
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            text: backend.aiGeneratedSql
                            Keys.onPressed: (event) => {
                                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                                    && (event.modifiers & Qt.ControlModifier)) {
                                    event.accepted = true
                                    root.runManualSql()
                                }
                            }

                            Label {
                                visible: sqlEditor.text.length === 0 && !sqlEditor.activeFocus
                                anchors.fill: parent
                                text: qsTr("Generated SQL appears here, or write a SELECT query directly and click Run SQL…")
                                color: win.textSubtle
                                font.family: "monospace"
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }

            // Error banner
            Rectangle {
                id: aiErrorBanner
                objectName: "aiErrorBanner"
                visible: backend.aiError !== ""
                Layout.fillWidth: true
                Layout.preferredHeight: aiErrLbl.implicitHeight + 14
                radius: Math.min(4, theme.radius)
                color: win.dangerBg
                border.width: 1
                border.color: win.dangerBorder

                Label {
                    id: aiErrLbl
                    anchors.fill: parent
                    anchors.margins: 7
                    text: backend.aiError
                    color: win.dangerText
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }
            }

            // Results Header Row
            RowLayout {
                visible: backend.aiResultColumns.length > 0
                Layout.fillWidth: true
                spacing: 10

                Label {
                    objectName: "aiResultSummary"
                    text: backend.aiResultTruncated
                        ? qsTr("%Ln rows", "", backend.aiResultTotalRows) + " · " + qsTr("showing first %1").arg(backend.aiResultRows.length)
                        : qsTr("%Ln rows", "", backend.aiResultTotalRows)
                    color: win.textSecondary
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                }

                Label {
                    text: {
                        var _ = translator.language
                        return Math.max(1, Math.round(backend.aiResultElapsedMs)).toLocaleString(Qt.locale(), 'f', 0) + " ms"
                    }
                    color: win.textSubtle
                    font.pixelSize: 11
                }

                Label {
                    visible: root.recordIndexColumn >= 0 && backend.aiMatchedRecordCount > 0
                    text: qsTr("Click a row to jump to that record")
                    color: win.textSubtle
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Item {
                    visible: !(root.recordIndexColumn >= 0 && backend.aiMatchedRecordCount > 0)
                    Layout.fillWidth: true
                }

                DialogButton {
                    id: applyFilterBtn
                    objectName: "aiApplyFilterBtn"
                    visible: backend.aiMatchedRecordCount > 0
                    primary: true
                    text: qsTr("Apply to table (%1)").arg(backend.aiMatchedRecordCount)
                    onClicked: {
                        backend.applyAiResultsToTable()
                        root.closeRequested()
                    }
                }
            }

            // Results Table / Empty Hint Area
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Math.min(4, theme.radius)
                color: win.surfaceBase
                border.width: 1
                border.color: win.borderDefault
                clip: true

                // Empty state when no query has been executed yet
                ColumnLayout {
                    visible: backend.aiResultColumns.length === 0
                    anchors.centerIn: parent
                    width: Math.min(540, parent.width - 40)
                    spacing: 10

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Query your tables in plain language or SQL")
                        color: win.textSecondary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Runs locally with llama.cpp against a read-only SQLite snapshot of all tables, computed formulas, and attachment names.")
                        color: win.textMuted
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }

                    // Example quick prompts
                    Flow {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: 4
                        spacing: 8

                        Repeater {
                            model: [
                                qsTr("Count all records"),
                                qsTr("Show the first 10 records"),
                                qsTr("Summarize totals by category or status")
                            ]

                            Rectangle {
                                required property string modelData
                                height: 28
                                width: exLbl.implicitWidth + 18
                                radius: Math.min(4, theme.radius)
                                color: exHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: win.borderDefault

                                Label {
                                    id: exLbl
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: win.textSecondary
                                    font.pixelSize: 11
                                }
                                HoverHandler { id: exHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler {
                                    onTapped: {
                                        promptInput.text = modelData
                                        promptInput.forceActiveFocus()
                                    }
                                }
                            }
                        }
                    }
                }

                // Results grid (horizontal + vertical scrolling)
                Flickable {
                    id: resultsFlick
                    visible: backend.aiResultColumns.length > 0
                    anchors.fill: parent
                    anchors.margins: 1
                    contentWidth: root.totalTableWidth
                    contentHeight: height
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

                    Column {
                        width: root.totalTableWidth
                        height: resultsFlick.height

                        // Header row
                        Rectangle {
                            width: parent.width
                            height: 34
                            color: win.surfaceAlt

                            Row {
                                anchors.fill: parent
                                Repeater {
                                    model: backend.aiResultColumns

                                    Item {
                                        required property string modelData
                                        required property int index
                                        width: root.columnWidthFor(index)
                                        height: 34

                                        Label {
                                            anchors.fill: parent
                                            anchors.leftMargin: 10
                                            anchors.rightMargin: 10
                                            verticalAlignment: Text.AlignVCenter
                                            text: modelData
                                            color: win.textMuted
                                            font.pixelSize: 11
                                            font.weight: Font.DemiBold
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 1
                                color: win.borderDefault
                            }
                        }

                        // Rows ListView
                        ListView {
                            id: resultsList
                            objectName: "aiResultsList"
                            width: parent.width
                            height: Math.max(0, parent.height - 34)
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            model: backend.aiResultRows

                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                id: resRow
                                required property var modelData
                                required property int index
                                width: resultsList.width
                                height: 34
                                color: rowHover.hovered
                                    ? win.surfaceHover
                                    : (index % 2 === 1 ? win.surfaceAlt : win.surfaceBase)

                                readonly property int linkedRecordIndex: {
                                    if (root.recordIndexColumn < 0 || !modelData || root.recordIndexColumn >= modelData.length)
                                        return 0
                                    const n = parseInt(modelData[root.recordIndexColumn], 10)
                                    return isNaN(n) ? 0 : n
                                }

                                Row {
                                    anchors.fill: parent
                                    Repeater {
                                        model: resRow.modelData

                                        Item {
                                            required property string modelData
                                            required property int index
                                            width: root.columnWidthFor(index)
                                            height: 34

                                            Label {
                                                anchors.fill: parent
                                                anchors.leftMargin: 10
                                                anchors.rightMargin: 10
                                                verticalAlignment: Text.AlignVCenter
                                                text: modelData === "" ? "—" : modelData
                                                color: modelData === "" ? win.textSubtle : win.textPrimary
                                                font.pixelSize: 12
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    width: parent.width
                                    height: 1
                                    color: win.borderSubtle
                                }

                                HoverHandler {
                                    id: rowHover
                                    cursorShape: resRow.linkedRecordIndex > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                                }
                                TapHandler {
                                    onTapped: {
                                        if (resRow.linkedRecordIndex > 0 && backend.jumpToRecord(resRow.linkedRecordIndex))
                                            root.closeRequested()
                                    }
                                }
                            }

                            Label {
                                visible: backend.aiResultRows.length === 0
                                anchors.centerIn: parent
                                text: qsTr("Query returned 0 rows.")
                                color: win.textMuted
                                font.pixelSize: 13
                            }
                        }
                    }
                }
            }

            // Footer row
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Read-only SQLite query · Enter to ask · Ctrl+Enter to run SQL · Esc to close")
                    color: win.textSubtle
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }

                DialogButton {
                    text: qsTr("Close")
                    onClicked: root.closeRequested()
                }
            }
        }
    }
}
