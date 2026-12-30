import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Aikku 1.0

ApplicationWindow {
    id: win
    width: 1120
    height: 720
    minimumWidth: 780
    minimumHeight: 520
    visible: true
    title: backend.locked
        ? "aikku-database — " + qsTr("Locked")
        : (backend.currentTableName === "" ? "aikku-database" : "aikku-database — " + backend.currentTableName)
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    // Semantic surfaces, borders, and text derived from the active Omarchy theme
    // so the entire interface adapts cleanly to both light and dark palettes.
    function mixColor(a, b, t) {
        const ca = Qt.color(a)
        const cb = Qt.color(b)
        return Qt.rgba(
            ca.r + (cb.r - ca.r) * t,
            ca.g + (cb.g - ca.g) * t,
            ca.b + (cb.b - ca.b) * t,
            1.0
        )
    }

    readonly property color surfaceBase: theme.background
    readonly property color surfaceAlt: mixColor(theme.background, theme.foreground, theme.light ? 0.03 : 0.025)
    readonly property color surfaceSidebar: mixColor(theme.background, theme.foreground, theme.light ? 0.05 : 0.04)
    readonly property color surfaceCard: mixColor(theme.background, theme.foreground, theme.light ? 0.075 : 0.065)
    readonly property color surfaceInput: theme.light ? Qt.lighter(theme.background, 1.04) : mixColor(theme.background, theme.foreground, 0.035)
    readonly property color surfaceHover: mixColor(theme.background, theme.foreground, theme.light ? 0.10 : 0.09)
    readonly property color surfaceSelected: theme.light
        ? mixColor(theme.background, theme.accent, 0.12)
        : mixColor(theme.background, theme.foreground, 0.08)
    readonly property color surfaceButton: mixColor(theme.background, theme.foreground, theme.light ? 0.085 : 0.085)
    readonly property color surfaceButtonHover: mixColor(theme.background, theme.foreground, theme.light ? 0.135 : 0.135)
    readonly property color surfaceButtonDown: mixColor(theme.background, theme.foreground, theme.light ? 0.18 : 0.18)
    readonly property color borderSubtle: mixColor(theme.background, theme.foreground, theme.light ? 0.11 : 0.10)
    readonly property color borderDefault: mixColor(theme.background, theme.foreground, theme.light ? 0.17 : 0.16)
    readonly property color borderStrong: mixColor(theme.background, theme.foreground, theme.light ? 0.26 : 0.24)
    readonly property color textPrimary: theme.foreground
    readonly property color textSecondary: mixColor(theme.foreground, theme.background, theme.light ? 0.22 : 0.18)
    readonly property color textMuted: mixColor(theme.foreground, theme.background, theme.light ? 0.40 : 0.42)
    readonly property color textSubtle: mixColor(theme.foreground, theme.background, theme.light ? 0.50 : 0.54)
    readonly property color scrimColor: theme.light ? "#66000000" : "#cc000000"
    readonly property color scrimLight: theme.light ? "#55000000" : "#9909090c"
    readonly property color dangerBg: mixColor(theme.background, theme.colors.red, theme.light ? 0.14 : 0.24)
    readonly property color dangerBgHover: mixColor(theme.background, theme.colors.red, theme.light ? 0.22 : 0.34)
    readonly property color dangerBorder: mixColor(theme.background, theme.colors.red, theme.light ? 0.55 : 0.65)
    readonly property color dangerText: theme.light ? Qt.darker(theme.colors.red, 1.25) : mixColor(theme.colors.red, theme.foreground, 0.38)
    readonly property color successBg: mixColor(theme.background, theme.colors.green, theme.light ? 0.16 : 0.22)
    readonly property color successBorder: mixColor(theme.background, theme.colors.green, theme.light ? 0.55 : 0.65)
    readonly property color successText: theme.light ? Qt.darker(theme.colors.green, 1.45) : mixColor(theme.colors.green, theme.foreground, 0.35)
    readonly property color starBg: mixColor(theme.background, "#f59e0b", theme.light ? 0.16 : 0.20)
    readonly property color starColor: theme.light ? "#d97706" : "#fbbf24"
    readonly property color dropHighlight: mixColor(theme.background, theme.accent, theme.light ? 0.12 : 0.18)

    // Modal state
    property bool helpVisible: false
    property bool sampleDialogVisible: false
    property bool tableDialogVisible: false
    property int editingTableId: 0
    property string tableDialogName: ""
    property bool tableDialogLifo: true

    property bool fieldsDialogVisible: false
    property int editingFieldId: 0
    property string fieldFormName: ""
    property string fieldFormDatatype: "Text"
    property string fieldFormItems: ""
    property bool fieldFormObligatoire: false
    property bool fieldFormFiltre: false
    property string fieldFormOperation: ""
    property string fieldFormDescription: ""

    property bool recordDialogVisible: false
    property int editingRecordIndex: 0
    property var recordFormValues: ({})
    property bool recordDirty: false
    signal recordFormReset()

    property bool deleteTableConfirmVisible: false
    property bool deleteRecordConfirmVisible: false
    property bool discardRecordConfirmVisible: false
    property bool quitConfirmVisible: false

    property bool imagePreviewVisible: false
    property string imagePreviewUrl: ""
    property string imagePreviewTitle: ""
    property string imagePreviewMeta: ""
    property real imagePreviewZoom: 1.0

    property bool passwordDialogVisible: false
    property int passwordDialogTab: 0
    property string passwordDialogError: ""
    property bool showPasswords: false
    property bool showUnlockPassword: false

    property bool printDialogVisible: false
    property string printScope: "filtered"
    property string printLayoutMode: "table"
    property string printOrientation: "auto"
    property string printPaperSize: backend.defaultPaperSize()
    property bool printIncludeImages: true
    property bool printIncludeFooter: true
    property bool printIncludeRecordNumbers: true

    property bool aiDialogVisible: false

    readonly property bool overlayOpen: helpVisible || sampleDialogVisible || tableDialogVisible || fieldsDialogVisible
        || recordDialogVisible || deleteTableConfirmVisible || deleteRecordConfirmVisible
        || discardRecordConfirmVisible || quitConfirmVisible || imagePreviewVisible
        || passwordDialogVisible || printDialogVisible || aiDialogVisible || backend.locked || backend.busy
    readonly property bool typingInSearch: searchInput.activeFocus

    readonly property bool tableHasImageField: {
        var flist = backend.fields
        for (let i = 0; i < flist.length; ++i) {
            if (flist[i].datatype === "Image")
                return true
        }
        return false
    }

    readonly property var datatypesModel: [
        { code: "Text", label: qsTr("Text") },
        { code: "Number", label: qsTr("Number") },
        { code: "Euros", label: qsTr("Euros") },
        { code: "Date", label: qsTr("Date") },
        { code: "YesNo", label: qsTr("Yes / No") },
        { code: "List", label: qsTr("List") },
        { code: "Status", label: qsTr("Status") },
        { code: "Relation", label: qsTr("Relation") },
        { code: "Formula", label: qsTr("Formula") },
        { code: "Tags", label: qsTr("Tags") },
        { code: "Stars", label: qsTr("Stars") },
        { code: "URL", label: qsTr("URL") },
        { code: "Email", label: qsTr("Email") },
        { code: "Image", label: qsTr("Image") },
        { code: "File", label: qsTr("File") }
    ]

    readonly property string relationTargetTable: {
        var raw = fieldFormItems.trim()
        var idx = raw.indexOf(":")
        return (idx >= 0 ? raw.slice(0, idx) : raw).trim()
    }

    readonly property string relationTargetField: {
        var raw = fieldFormItems.trim()
        var idx = raw.indexOf(":")
        return idx >= 0 ? raw.slice(idx + 1).trim() : ""
    }

    readonly property var relationTargetFieldNames: {
        var target = relationTargetTable.toLowerCase()
        if (target === "")
            return []
        var tlist = backend.tables
        for (let i = 0; i < tlist.length; ++i) {
            if (String(tlist[i].name).toLowerCase() === target)
                return tlist[i].fieldNames || []
        }
        return []
    }

    function setRelationTarget(tableName, fieldName) {
        var t = String(tableName || "").trim()
        var f = String(fieldName || "").trim()
        if (t === "") {
            fieldFormItems = ""
            return
        }
        if (f === "") {
            let tlist = backend.tables
            for (let i = 0; i < tlist.length; ++i) {
                if (String(tlist[i].name).toLowerCase() === t.toLowerCase()) {
                    let fnames = tlist[i].fieldNames || []
                    for (let j = 0; j < fnames.length; ++j) {
                        let low = String(fnames[j]).toLowerCase()
                        if (low === "name" || low === "nom" || low === "title") {
                            f = fnames[j]
                            break
                        }
                    }
                    if (f === "" && fnames.length > 0)
                        f = fnames[0]
                    break
                }
            }
        }
        fieldFormItems = f !== "" ? (t + ":" + f) : t
    }

    function datatypeLabel(code) {
        var _ = translator.language
        for (let i = 0; i < datatypesModel.length; ++i) {
            if (datatypesModel[i].code === code)
                return datatypesModel[i].label
        }
        return code
    }

    function formatNumber(val, decimals) {
        var _ = translator.language
        return Number(val).toLocaleString(Qt.locale(), 'f', decimals)
    }

    function starsText(val) {
        var n = Math.max(0, Math.min(5, Math.round(Number(val) || 0)))
        var out = ""
        for (let i = 1; i <= 5; ++i)
            out += (i <= n) ? "★" : "☆"
        return out
    }

    function fileBadgeColor(ext) {
        var e = String(ext || "").toUpperCase()
        if (e === "PDF")
            return "#b91c1c"
        if (e === "DOC" || e === "DOCX" || e === "ODT" || e === "RTF")
            return "#2563eb"
        if (e === "XLS" || e === "XLSX" || e === "ODS" || e === "CSV")
            return "#15803d"
        if (e === "ZIP" || e === "TAR" || e === "GZ" || e === "7Z" || e === "RAR")
            return "#b45309"
        return "#3f3f4a"
    }

    function formatCellDisplay(datatype, rawValue, isNumeric, numericValue) {
        var _ = translator.language
        if (rawValue === "")
            return "—"
        if (datatype === "YesNo")
            return rawValue === "true" ? qsTr("Yes") : qsTr("No")
        if (datatype === "Euros" && isNumeric)
            return formatNumber(numericValue, 2) + " €"
        if ((datatype === "Number" || datatype === "Formula") && isNumeric) {
            let dec = rawValue.indexOf(".") >= 0 ? 2 : 0
            return formatNumber(numericValue, dec)
        }
        if (datatype === "Stars")
            return starsText(numericValue)
        return rawValue
    }

    function formatFooterDisplay(fieldObj) {
        var _ = translator.language
        if (!fieldObj.hasFooter)
            return ""
        var opLabel = fieldObj.operation === "Average" ? qsTr("Avg") : qsTr("Sum")
        var formatted = formatNumber(fieldObj.footerValue, fieldObj.datatype === "Euros" || fieldObj.operation === "Average" ? 2 : 0)
        if (fieldObj.datatype === "Euros")
            formatted += " €"
        return opLabel + ": " + formatted
    }

    function openNewTableDialog() {
        backend.clearMessages()
        editingTableId = 0
        tableDialogName = ""
        tableDialogLifo = true
        tableDialogVisible = true
        tableNameInput.forceActiveFocus()
    }

    function openEditTableDialog() {
        if (backend.currentTableId <= 0)
            return
        backend.clearMessages()
        editingTableId = backend.currentTableId
        tableDialogName = backend.currentTableName
        tableDialogLifo = backend.currentTableLifo
        tableDialogVisible = true
        tableNameInput.forceActiveFocus()
    }

    function submitTableDialog() {
        if (editingTableId > 0) {
            if (backend.updateTable(editingTableId, tableDialogName, tableDialogLifo))
                tableDialogVisible = false
        } else {
            let newId = backend.createTable(tableDialogName, tableDialogLifo)
            if (newId > 0) {
                tableDialogVisible = false
                openFieldsDialog()
            }
        }
    }

    function resetFieldForm() {
        editingFieldId = 0
        fieldFormName = ""
        fieldFormDatatype = "Text"
        fieldFormItems = ""
        fieldFormObligatoire = false
        fieldFormFiltre = false
        fieldFormOperation = ""
        fieldFormDescription = ""
    }

    function openFieldsDialog() {
        if (backend.currentTableId <= 0)
            return
        backend.clearMessages()
        resetFieldForm()
        fieldsDialogVisible = true
        fieldNameInput.forceActiveFocus()
    }

    function startEditField(fieldObj) {
        editingFieldId = fieldObj.id
        fieldFormName = fieldObj.name
        fieldFormDatatype = fieldObj.datatype
        fieldFormItems = fieldObj.items
        fieldFormObligatoire = fieldObj.obligatoire
        fieldFormFiltre = fieldObj.filtre
        fieldFormOperation = fieldObj.operation
        fieldFormDescription = fieldObj.description
        fieldNameInput.forceActiveFocus()
    }

    function submitFieldForm() {
        var ok = false
        if (editingFieldId > 0) {
            ok = backend.updateField(editingFieldId, fieldFormName, fieldFormDatatype,
                                     fieldFormItems, fieldFormObligatoire, fieldFormFiltre,
                                     fieldFormOperation, fieldFormDescription)
        } else {
            ok = backend.addField(fieldFormName, fieldFormDatatype,
                                  fieldFormItems, fieldFormObligatoire, fieldFormFiltre,
                                  fieldFormOperation, fieldFormDescription) > 0
        }
        if (ok) {
            resetFieldForm()
            fieldNameInput.forceActiveFocus()
        }
    }

    function openRecordDialog(recIdx) {
        if (backend.currentTableId <= 0)
            return
        if (backend.fieldCount === 0) {
            openFieldsDialog()
            return
        }
        backend.clearMessages()
        editingRecordIndex = recIdx
        var initial = {}
        var flist = backend.fields
        if (recIdx > 0) {
            let existing = backend.recordValues(recIdx)
            for (let j = 0; j < flist.length; ++j) {
                let k = String(flist[j].id)
                initial[k] = existing[k] !== undefined ? String(existing[k]) : ""
            }
        } else {
            for (let i = 0; i < flist.length; ++i) {
                let f = flist[i]
                if (f.datatype === "YesNo")
                    initial[String(f.id)] = "false"
                else if (f.datatype === "Date")
                    initial[String(f.id)] = Qt.formatDate(new Date(), "yyyy-MM-dd")
                else if (f.datatype === "Stars")
                    initial[String(f.id)] = "3"
                else if ((f.datatype === "List" || f.datatype === "Status" || (f.datatype === "Relation" && f.obligatoire)) && f.choices && f.choices.length > 0)
                    initial[String(f.id)] = f.choices[0]
                else
                    initial[String(f.id)] = ""
            }
        }
        recordFormValues = initial
        recordDirty = false
        recordDialogVisible = true
        recordFormReset()
        Qt.callLater(function() {
            for (let idx = 0; idx < recordFieldsRepeater.count; ++idx) {
                let item = recordFieldsRepeater.itemAt(idx)
                if (item && typeof item["focusInput"] === "function" && item["focusInput"]())
                    break
            }
        })
    }

    function setRecordFieldValue(fieldId, val) {
        var copy = Object.assign({}, recordFormValues)
        var key = String(fieldId)
        if (copy[key] !== val) {
            copy[key] = val
            recordFormValues = copy
            recordDirty = true
        }
    }

    function submitRecordDialog(refill) {
        var savedIdx = backend.saveRecord(editingRecordIndex, recordFormValues)
        if (savedIdx > 0) {
            recordDirty = false
            if (refill)
                openRecordDialog(0)
            else
                recordDialogVisible = false
        }
    }

    function closeRecordDialog() {
        if (recordDirty) {
            discardRecordConfirmVisible = true
            return
        }
        recordDialogVisible = false
    }

    function openImagePreview(url, filename, width, height, fieldName) {
        if (!url || url === "")
            return
        imagePreviewUrl = url
        var title = filename && filename !== "" ? filename : (fieldName || qsTr("Image"))
        if (fieldName && fieldName !== "" && filename && filename !== "")
            title = fieldName + " — " + filename
        imagePreviewTitle = title
        imagePreviewMeta = (width > 0 && height > 0) ? (width + " × " + height + " px") : ""
        imagePreviewZoom = 1.0
        imagePreviewVisible = true
    }

    function closeImagePreview() {
        imagePreviewVisible = false
        imagePreviewZoom = 1.0
    }

    function adjustImagePreviewZoom(delta) {
        imagePreviewZoom = Math.max(1.0, Math.min(4.0, Math.round((imagePreviewZoom + delta) * 4) / 4))
    }

    function openPasswordDialog() {
        if (backend.locked)
            return
        backend.clearMessages()
        passwordDialogError = ""
        passwordDialogTab = 0
        showPasswords = false
        currentPasswordInput.text = ""
        newPasswordInput.text = ""
        confirmPasswordInput.text = ""
        passwordDialogVisible = true
        Qt.callLater(function() {
            if (backend.encrypted)
                currentPasswordInput.forceActiveFocus()
            else
                newPasswordInput.forceActiveFocus()
        })
    }

    function closePasswordDialog() {
        currentPasswordInput.text = ""
        newPasswordInput.text = ""
        confirmPasswordInput.text = ""
        passwordDialogError = ""
        showPasswords = false
        passwordDialogVisible = false
    }

    function submitPasswordDialog() {
        passwordDialogError = ""
        if (!backend.encrypted) {
            if (newPasswordInput.text.length === 0) {
                passwordDialogError = qsTr("Password cannot be empty.")
                newPasswordInput.forceActiveFocus()
                return
            }
            if (newPasswordInput.text !== confirmPasswordInput.text) {
                passwordDialogError = qsTr("Passwords do not match.")
                confirmPasswordInput.forceActiveFocus()
                return
            }
            if (backend.setPassword(newPasswordInput.text))
                closePasswordDialog()
            else
                passwordDialogError = backend.errorMessage
            return
        }

        if (currentPasswordInput.text.length === 0) {
            passwordDialogError = qsTr("Enter your current password.")
            currentPasswordInput.forceActiveFocus()
            return
        }

        if (passwordDialogTab === 0) {
            if (newPasswordInput.text.length === 0) {
                passwordDialogError = qsTr("Password cannot be empty.")
                newPasswordInput.forceActiveFocus()
                return
            }
            if (newPasswordInput.text !== confirmPasswordInput.text) {
                passwordDialogError = qsTr("Passwords do not match.")
                confirmPasswordInput.forceActiveFocus()
                return
            }
            if (backend.changePassword(currentPasswordInput.text, newPasswordInput.text))
                closePasswordDialog()
            else
                passwordDialogError = backend.errorMessage
        } else {
            if (backend.removePassword(currentPasswordInput.text))
                closePasswordDialog()
            else
                passwordDialogError = backend.errorMessage
        }
    }

    function openPrintDialog() {
        if (backend.currentTableId <= 0 || backend.fieldCount === 0)
            return
        backend.clearMessages()
        printScope = backend.checkedRecordCount > 0 ? "selected" : "filtered"
        printPreviewItem.currentPage = 0
        printDialogVisible = true
        printPreviewItem.refresh()
    }

    function closePrintDialog() {
        printDialogVisible = false
    }

    function openAiDialog() {
        if (backend.currentTableId <= 0 || backend.fieldCount === 0)
            return
        backend.clearMessages()
        aiDialogVisible = true
        aiQueryDialog.openDialog()
    }

    function closeAiDialog() {
        if (backend.aiBusy)
            backend.cancelAiQuery()
        aiDialogVisible = false
    }

    function triggerPrint() {
        if (printPreviewItem.recordCount <= 0)
            return
        printDialogVisible = false
        backend.printRecordsDialog(
            printScope, printLayoutMode, printOrientation, printPaperSize,
            printIncludeImages, printIncludeFooter, printIncludeRecordNumbers, theme.accent)
    }

    function triggerSavePdf() {
        if (printPreviewItem.recordCount <= 0)
            return
        printDialogVisible = false
        backend.savePrintPdfDialog(
            printScope, printLayoutMode, printOrientation, printPaperSize,
            printIncludeImages, printIncludeFooter, printIncludeRecordNumbers, theme.accent)
    }

    function submitUnlock() {
        if (backend.unlock(unlockPasswordInput.text)) {
            unlockPasswordInput.text = ""
            showUnlockPassword = false
        } else {
            unlockPasswordInput.selectAll()
            unlockPasswordInput.forceActiveFocus()
        }
    }

    Component.onCompleted: {
        if (backend.locked)
            Qt.callLater(function() { unlockPasswordInput.forceActiveFocus() })
    }

    Connections {
        target: backend
        function onImagePicked(fieldId, blobRef) {
            if (win.recordDialogVisible && blobRef !== "")
                win.setRecordFieldValue(fieldId, blobRef)
        }
        function onFilePicked(fieldId, blobRef) {
            if (win.recordDialogVisible && blobRef !== "")
                win.setRecordFieldValue(fieldId, blobRef)
        }
        function onSecurityChanged() {
            if (backend.locked) {
                win.helpVisible = false
                win.sampleDialogVisible = false
                win.tableDialogVisible = false
                win.fieldsDialogVisible = false
                win.recordDialogVisible = false
                win.deleteTableConfirmVisible = false
                win.deleteRecordConfirmVisible = false
                win.discardRecordConfirmVisible = false
                win.quitConfirmVisible = false
                win.imagePreviewVisible = false
                win.printDialogVisible = false
                win.recordFormValues = ({})
                win.recordDirty = false
                win.closePasswordDialog()
                unlockPasswordInput.text = ""
                win.showUnlockPassword = false
                Qt.callLater(function() { unlockPasswordInput.forceActiveFocus() })
            }
        }
    }

    function handleSpaceAction() {
        if (backend.tableCount === 0)
            openNewTableDialog()
        else if (backend.fieldCount === 0)
            openFieldsDialog()
        else
            openRecordDialog(0)
    }

    function requestQuit() {
        if (recordDialogVisible && recordDirty) {
            quitConfirmVisible = true
            return
        }
        Qt.quit()
    }

    // Keyboard shortcuts
    Shortcut {
        sequence: "?"
        enabled: !win.typingInSearch && !win.sampleDialogVisible && !win.tableDialogVisible && !win.fieldsDialogVisible && !win.recordDialogVisible && !win.imagePreviewVisible && !win.passwordDialogVisible && !win.printDialogVisible && !win.aiDialogVisible && !backend.locked
        onActivated: win.helpVisible = !win.helpVisible
    }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (backend.locked) return
            if (win.imagePreviewVisible) win.closeImagePreview()
            else if (win.helpVisible) win.helpVisible = false
            else if (win.aiDialogVisible) win.closeAiDialog()
            else if (win.printDialogVisible) win.closePrintDialog()
            else if (win.passwordDialogVisible) win.closePasswordDialog()
            else if (win.quitConfirmVisible) win.quitConfirmVisible = false
            else if (win.discardRecordConfirmVisible) win.discardRecordConfirmVisible = false
            else if (win.deleteRecordConfirmVisible) win.deleteRecordConfirmVisible = false
            else if (win.deleteTableConfirmVisible) win.deleteTableConfirmVisible = false
            else if (win.recordDialogVisible) win.closeRecordDialog()
            else if (win.fieldsDialogVisible) win.fieldsDialogVisible = false
            else if (win.tableDialogVisible) win.tableDialogVisible = false
            else if (win.sampleDialogVisible) win.sampleDialogVisible = false
            else if (win.typingInSearch) {
                searchInput.focus = false
                backend.searchText = ""
            }
        }
    }
    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: win.requestQuit()
    }
    Shortcut {
        sequences: ["+", "="]
        enabled: win.imagePreviewVisible
        onActivated: win.adjustImagePreviewZoom(0.5)
    }
    Shortcut {
        sequence: "-"
        enabled: win.imagePreviewVisible
        onActivated: win.adjustImagePreviewZoom(-0.5)
    }
    Shortcut {
        sequence: "0"
        enabled: win.imagePreviewVisible
        onActivated: win.imagePreviewZoom = 1.0
    }
    Shortcut {
        sequence: "Q"
        enabled: !win.overlayOpen && !win.typingInSearch
        onActivated: win.requestQuit()
    }
    Shortcut {
        sequence: "Space"
        enabled: !win.overlayOpen && !win.typingInSearch
        onActivated: win.handleSpaceAction()
    }
    Shortcut {
        sequence: "N"
        enabled: !win.overlayOpen && !win.typingInSearch
        onActivated: win.openNewTableDialog()
    }
    Shortcut {
        sequence: "R"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.currentTableId > 0
        onActivated: win.openEditTableDialog()
    }
    Shortcut {
        sequence: "F"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.currentTableId > 0
        onActivated: win.openFieldsDialog()
    }
    Shortcut {
        sequence: "/"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.fieldCount > 0
        onActivated: searchInput.forceActiveFocus()
    }
    Shortcut {
        sequence: "I"
        enabled: !win.overlayOpen && !win.typingInSearch
        onActivated: backend.importCsvDialog(0)
    }
    Shortcut {
        sequence: "E"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.currentTableId > 0 && backend.fieldCount > 0
        onActivated: backend.exportCsvDialog()
    }
    Shortcut {
        sequence: "O"
        enabled: !win.overlayOpen && !win.typingInSearch
        onActivated: backend.openDatabaseDialog()
    }
    Shortcut {
        sequence: "P"
        enabled: !win.overlayOpen && !win.typingInSearch
        onActivated: win.openPasswordDialog()
    }
    Shortcut {
        sequence: "L"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.encrypted
        onActivated: backend.lock()
    }
    Shortcut {
        sequence: "Ctrl+P"
        enabled: !win.overlayOpen && backend.currentTableId > 0 && backend.fieldCount > 0
        onActivated: win.openPrintDialog()
    }
    Shortcut {
        sequence: "A"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.currentTableId > 0 && backend.fieldCount > 0
        onActivated: win.openAiDialog()
    }
    Shortcut {
        sequence: "S"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.selectedRecordIndex > 0
        onActivated: backend.toggleRecordChecked(backend.selectedRecordIndex)
    }
    Shortcut {
        sequence: "Ctrl+A"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.recordCount > 0
        onActivated: backend.toggleAllVisibleChecked()
    }
    Shortcut {
        sequence: "Left"
        enabled: win.printDialogVisible
        onActivated: printPreviewItem.currentPage = Math.max(0, printPreviewItem.currentPage - 1)
    }
    Shortcut {
        sequence: "Right"
        enabled: win.printDialogVisible
        onActivated: printPreviewItem.currentPage = Math.min(Math.max(0, printPreviewItem.pageCount - 1), printPreviewItem.currentPage + 1)
    }
    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: !win.overlayOpen && !win.typingInSearch && backend.selectedRecordIndex > 0
        onActivated: win.openRecordDialog(backend.selectedRecordIndex)
    }
    Shortcut {
        sequences: ["Delete", "X"]
        enabled: !win.overlayOpen && !win.typingInSearch && backend.selectedRecordIndex > 0
        onActivated: win.deleteRecordConfirmVisible = true
    }
    Shortcut {
        sequence: "Up"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.recordCount > 0
        onActivated: backend.selectedRowIndex = Math.max(0, backend.selectedRowIndex - 1)
    }
    Shortcut {
        sequence: "Down"
        enabled: !win.overlayOpen && !win.typingInSearch && backend.recordCount > 0
        onActivated: backend.selectedRowIndex = Math.min(backend.recordCount - 1, backend.selectedRowIndex + 1)
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: !win.overlayOpen && backend.canUndo
        onActivated: backend.undo()
    }
    Shortcut {
        sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]
        enabled: !win.overlayOpen && backend.canRedo
        onActivated: backend.redo()
    }

    // 1..9 table switch shortcuts
    Repeater {
        model: 9
        Item {
            required property int index
            Shortcut {
                sequence: String(parent.index + 1)
                enabled: !win.overlayOpen && !win.typingInSearch && parent.index < backend.tableCount
                onActivated: backend.selectTableByIndex(parent.index)
            }
        }
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        id: rootContent
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        HoverHandler {
            id: contentHover
        }

        RowLayout {
            id: workspaceRow
            visible: !backend.locked
            anchors.fill: parent
            spacing: 0

            // --- Left Sidebar: Tables list ---
            Rectangle {
                Layout.preferredWidth: 250
                Layout.fillHeight: true
                color: win.surfaceSidebar

                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 1
                    color: win.borderSubtle
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 12

                    // App title and current SQLite file
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            Layout.preferredWidth: 10
                            Layout.preferredHeight: 10
                            radius: 5
                            color: theme.accent
                        }
                        Label {
                            text: "AIKKU"
                            color: win.textPrimary
                            font.pixelSize: 15
                            font.weight: Font.Bold
                            font.letterSpacing: 1.2
                        }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            Layout.preferredHeight: 24
                            Layout.preferredWidth: Math.min(130, dbLabel.implicitWidth + 14)
                            radius: Math.min(4, theme.radius)
                            color: dbHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: backend.encrypted ? theme.accent : win.borderDefault

                            Label {
                                id: dbLabel
                                anchors.fill: parent
                                anchors.leftMargin: 7
                                anchors.rightMargin: 7
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                text: backend.databaseName
                                color: win.textSecondary
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                            }
                            HoverHandler { id: dbHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: backend.openDatabaseDialog() }
                        }
                    }

                    // Password Protection & Lock controls
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Rectangle {
                            id: passwordSettingsBtn
                            objectName: backend.encrypted ? "passwordSettingsBtn" : "protectDbBtn"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 28
                            radius: Math.min(4, theme.radius)
                            color: pwdBtnHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: backend.encrypted ? theme.accent : win.borderDefault

                            RowLayout {
                                anchors.centerIn: parent
                                width: Math.min(implicitWidth, parent.width - 14)
                                spacing: 6

                                LockIcon {
                                    locked: backend.encrypted
                                    size: 12
                                    color: backend.encrypted ? theme.accent : win.textMuted
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: backend.encrypted ? qsTr("Password") : qsTr("Protect database")
                                    color: backend.encrypted ? win.textPrimary : win.textSecondary
                                    font.pixelSize: 11
                                    font.weight: backend.encrypted ? Font.DemiBold : Font.Normal
                                    elide: Text.ElideRight
                                }
                            }
                            HoverHandler { id: pwdBtnHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.openPasswordDialog() }
                        }

                        Rectangle {
                            id: lockNowBtn
                            objectName: "lockNowBtn"
                            visible: backend.encrypted
                            Layout.preferredHeight: 28
                            Layout.preferredWidth: lockNowRow.implicitWidth + 16
                            radius: Math.min(4, theme.radius)
                            color: lockNowHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault

                            RowLayout {
                                id: lockNowRow
                                anchors.centerIn: parent
                                spacing: 5

                                LockIcon {
                                    locked: true
                                    size: 11
                                    color: win.textPrimary
                                }
                                Label {
                                    text: qsTr("Lock")
                                    color: win.textPrimary
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                }
                            }
                            HoverHandler { id: lockNowHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: backend.lock() }
                        }
                    }

                    // Section header: Tables + New button
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            text: qsTr("Tables")
                            color: win.textMuted
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                        Label {
                            text: "· " + qsTr("%n tables", "", backend.tableCount)
                            color: win.textSubtle
                            font.pixelSize: 12
                        }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            id: newTableSidebarBtn
                            objectName: "newTableSidebarBtn"
                            Layout.preferredHeight: 26
                            Layout.preferredWidth: newTableSidebarLbl.implicitWidth + 16
                            radius: Math.min(4, theme.radius)
                            color: newTableSidebarHover.hovered ? Qt.darker(theme.accent, 1.08) : theme.accent

                            Label {
                                id: newTableSidebarLbl
                                anchors.centerIn: parent
                                text: "+ " + qsTr("New")
                                color: theme.accentForeground
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }
                            HoverHandler { id: newTableSidebarHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.openNewTableDialog() }
                        }
                    }

                    // Tables ListView
                    ListView {
                        id: tablesListView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: backend.tables

                        delegate: Item {
                            id: tableDelegate
                            required property var modelData
                            required property int index
                            width: tablesListView.width
                            height: 54

                            readonly property bool isCurrent: modelData.id === backend.currentTableId

                            Rectangle {
                                anchors.fill: parent
                                radius: Math.min(4, theme.radius)
                                color: parent.isCurrent ? win.surfaceSelected : (tableItemHover.hovered ? win.surfaceHover : "transparent")
                                border.width: parent.isCurrent ? 1 : 0
                                border.color: parent.isCurrent ? theme.accent : "transparent"

                                Rectangle {
                                    visible: tableDelegate.isCurrent
                                    anchors.left: parent.left
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    width: 3
                                    radius: Math.min(2, theme.radius)
                                    color: theme.accent
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 8

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6

                                            Label {
                                                visible: index < 9
                                                text: String(index + 1)
                                                color: win.textSubtle
                                                font.pixelSize: 11
                                                font.family: "monospace"
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                text: modelData.name
                                                color: tableDelegate.isCurrent ? win.textPrimary : win.textSecondary
                                                font.pixelSize: 13
                                                font.weight: tableDelegate.isCurrent ? Font.DemiBold : Font.Normal
                                                elide: Text.ElideRight
                                            }
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: modelData.fieldSummary !== "" ? modelData.fieldSummary : qsTr("No attributes")
                                            color: win.textMuted
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Rectangle {
                                        Layout.preferredHeight: 20
                                        Layout.preferredWidth: Math.max(24, recCountBadge.implicitWidth + 10)
                                        radius: Math.min(4, theme.radius)
                                        color: win.surfaceCard
                                        border.width: 1
                                        border.color: win.borderDefault

                                        Label {
                                            id: recCountBadge
                                            anchors.centerIn: parent
                                            text: {
                                                var _ = translator.language
                                                return Number(modelData.recordCount).toLocaleString(Qt.locale(), 'f', 0)
                                            }
                                            color: win.textSecondary
                                            font.pixelSize: 11
                                        }
                                    }
                                }

                                HoverHandler { id: tableItemHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: backend.selectTable(modelData.id) }
                            }
                        }
                    }

                    // Bottom Sidebar Actions: Import CSV & Sample Table
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: win.borderSubtle
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 32
                            radius: Math.min(4, theme.radius)
                            color: importBtnHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault

                            Label {
                                anchors.centerIn: parent
                                text: qsTr("Import CSV")
                                color: win.textPrimary
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                            HoverHandler { id: importBtnHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: backend.importCsvDialog(0) }
                        }

                        Rectangle {
                            id: sampleBtn
                            objectName: "sampleBtn"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 32
                            radius: Math.min(4, theme.radius)
                            color: sampleBtnHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault

                            Label {
                                anchors.centerIn: parent
                                text: qsTr("Sample table")
                                color: win.textPrimary
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                            opacity: backend.busy ? 0.5 : 1.0
                            HoverHandler { id: sampleBtnHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                enabled: !backend.busy
                                onTapped: win.sampleDialogVisible = true
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            radius: Math.min(4, theme.radius)
                            color: helpCornerHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault

                            Label {
                                anchors.centerIn: parent
                                text: "?"
                                color: helpCornerHover.hovered ? win.textPrimary : win.textMuted
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }
                            HoverHandler { id: helpCornerHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.helpVisible = !win.helpVisible }
                        }
                    }
                }
            }

            // --- Right Main Panel ---
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Error / Notice Banner
                Rectangle {
                    visible: backend.errorMessage !== "" || backend.noticeMessage !== ""
                    Layout.fillWidth: true
                    Layout.preferredHeight: 38
                    color: backend.errorMessage !== "" ? win.dangerBg : win.surfaceCard

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: backend.errorMessage !== "" ? win.dangerBorder : theme.accent
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 10

                        Label {
                            Layout.fillWidth: true
                            text: backend.errorMessage !== "" ? backend.errorMessage : backend.noticeMessage
                            color: backend.errorMessage !== "" ? win.dangerText : theme.accent
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            Layout.preferredWidth: 24
                            Layout.preferredHeight: 24
                            radius: Math.min(4, theme.radius)
                            color: dismissHover.hovered ? win.surfaceButtonHover : "transparent"

                            Label {
                                anchors.centerIn: parent
                                text: "×"
                                color: win.textSecondary
                                font.pixelSize: 15
                            }
                            HoverHandler { id: dismissHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: backend.clearMessages() }
                        }
                    }
                }

                // Empty State 1: No Tables
                Item {
                    visible: backend.tableCount === 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(460, parent.width - 64)
                        spacing: 14

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("No tables yet")
                            color: win.textPrimary
                            font.pixelSize: 22
                            font.weight: Font.DemiBold
                            horizontalAlignment: Text.AlignHCenter
                        }

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Create a custom table with typed attributes, import a CSV collection, or load a sample table.")
                            color: win.textMuted
                            font.pixelSize: 14
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 12

                            DialogButton {
                                text: qsTr("New table")
                                primary: true
                                onClicked: win.openNewTableDialog()
                            }
                            DialogButton {
                                text: qsTr("Import CSV")
                                onClicked: backend.importCsvDialog(0)
                            }
                            DialogButton {
                                text: qsTr("Load sample")
                                enabled: !backend.busy
                                onClicked: win.sampleDialogVisible = true
                            }
                        }
                    }
                }

                // Active Table Workspace
                ColumnLayout {
                    visible: backend.currentTableId > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 0

                    // Top Table Toolbar
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 62
                        color: win.surfaceSidebar

                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: win.borderSubtle
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 20
                            anchors.rightMargin: 20
                            spacing: 10

                            Label {
                                text: backend.currentTableName
                                color: win.textPrimary
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                                Layout.maximumWidth: 280
                            }

                            Rectangle {
                                Layout.preferredHeight: 24
                                Layout.preferredWidth: topCountLabel.implicitWidth + 16
                                radius: Math.min(4, theme.radius)
                                color: win.surfaceButton
                                border.width: 1
                                border.color: win.borderDefault

                                Label {
                                    id: topCountLabel
                                    anchors.centerIn: parent
                                    text: qsTr("%n records", "", backend.recordCount)
                                    color: win.textSecondary
                                    font.pixelSize: 12
                                }
                            }

                            Item { Layout.fillWidth: true }

                            // Add Record Button (Primary)
                            Rectangle {
                                id: addRecordBtn
                                objectName: "addRecordBtn"
                                visible: backend.fieldCount > 0
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: addRecordLbl.implicitWidth + 24
                                radius: Math.min(4, theme.radius)
                                color: addRecHover.hovered ? Qt.darker(theme.accent, 1.08) : theme.accent

                                Label {
                                    id: addRecordLbl
                                    anchors.centerIn: parent
                                    text: "+ " + qsTr("Add record")
                                    color: theme.accentForeground
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                }
                                HoverHandler { id: addRecHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: win.openRecordDialog(0) }
                            }

                            // Attributes (Fields) Button
                            Rectangle {
                                id: attrsBtn
                                objectName: "attrsBtn"
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: attrsBtnLbl.implicitWidth + 22
                                radius: Math.min(4, theme.radius)
                                color: attrsBtnHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: win.borderDefault

                                Label {
                                    id: attrsBtnLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Attributes") + " (" + qsTr("%n fields", "", backend.fieldCount) + ")"
                                    color: win.textPrimary
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                HoverHandler { id: attrsBtnHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: win.openFieldsDialog() }
                            }

                            // Edit Table Button
                            Rectangle {
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: editTableLbl.implicitWidth + 20
                                radius: Math.min(4, theme.radius)
                                color: editTableHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: win.borderDefault

                                Label {
                                    id: editTableLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Edit table")
                                    color: win.textSecondary
                                    font.pixelSize: 12
                                }
                                HoverHandler { id: editTableHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: win.openEditTableDialog() }
                            }

                            // Export CSV Button
                            Rectangle {
                                visible: backend.fieldCount > 0
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: exportCsvLbl.implicitWidth + 20
                                radius: Math.min(4, theme.radius)
                                color: exportCsvHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: win.borderDefault

                                Label {
                                    id: exportCsvLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Export CSV")
                                    color: win.textSecondary
                                    font.pixelSize: 12
                                }
                                HoverHandler { id: exportCsvHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: backend.exportCsvDialog() }
                            }

                            // Ask AI (Text-to-SQL) Button
                            Rectangle {
                                id: askAiBtn
                                objectName: "askAiBtn"
                                visible: backend.fieldCount > 0
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: askAiLbl.implicitWidth + 20
                                radius: Math.min(4, theme.radius)
                                color: askAiHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: backend.aiFilterActive ? theme.accent : win.borderDefault

                                Label {
                                    id: askAiLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Ask AI")
                                    color: backend.aiFilterActive ? win.textPrimary : win.textSecondary
                                    font.pixelSize: 12
                                    font.weight: backend.aiFilterActive ? Font.DemiBold : Font.Normal
                                }
                                HoverHandler { id: askAiHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: win.openAiDialog() }
                            }

                            // Print Button
                            Rectangle {
                                id: printTableBtn
                                objectName: "printTableBtn"
                                visible: backend.fieldCount > 0
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: printBtnLbl.implicitWidth + 20
                                radius: Math.min(4, theme.radius)
                                color: printBtnHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: backend.checkedRecordCount > 0 ? theme.accent : win.borderDefault

                                Label {
                                    id: printBtnLbl
                                    anchors.centerIn: parent
                                    text: backend.checkedRecordCount > 0
                                        ? qsTr("Print") + " (" + backend.checkedRecordCount + ")"
                                        : qsTr("Print")
                                    color: backend.checkedRecordCount > 0 ? win.textPrimary : win.textSecondary
                                    font.pixelSize: 12
                                    font.weight: backend.checkedRecordCount > 0 ? Font.DemiBold : Font.Normal
                                }
                                HoverHandler { id: printBtnHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: win.openPrintDialog() }
                            }

                            // Delete Table Button
                            Rectangle {
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: delTableLbl.implicitWidth + 20
                                radius: Math.min(4, theme.radius)
                                color: delTableHover.hovered ? win.dangerBgHover : win.surfaceButton
                                border.width: 1
                                border.color: delTableHover.hovered ? win.dangerBorder : win.borderDefault

                                Label {
                                    id: delTableLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Delete")
                                    color: delTableHover.hovered ? win.dangerText : win.textSecondary
                                    font.pixelSize: 12
                                }
                                HoverHandler { id: delTableHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: win.deleteTableConfirmVisible = true }
                            }
                        }
                    }

                    // Search and Filter Bar
                    Rectangle {
                        visible: backend.fieldCount > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: 52
                        color: win.surfaceAlt

                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: win.borderSubtle
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 20
                            anchors.rightMargin: 20
                            spacing: 12

                            // Search Box
                            Rectangle {
                                Layout.preferredWidth: 230
                                Layout.preferredHeight: 32
                                radius: Math.min(4, theme.radius)
                                color: win.surfaceCard
                                border.width: searchInput.activeFocus ? 2 : 1
                                border.color: searchInput.activeFocus ? theme.accent : win.borderDefault

                                TextInput {
                                    id: searchInput
                                    objectName: "searchInput"
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: win.textPrimary
                                    font.pixelSize: 13
                                    selectByMouse: true
                                    clip: true
                                    text: backend.searchText
                                    onTextEdited: backend.searchText = text
                                    Keys.onReturnPressed: focus = false
                                    Keys.onEnterPressed: focus = false

                                    Label {
                                        anchors.fill: parent
                                        verticalAlignment: Text.AlignVCenter
                                        visible: searchInput.text === "" && !searchInput.activeFocus
                                        text: qsTr("Search records (/)")
                                        color: win.textSubtle
                                        font.pixelSize: 12
                                    }
                                }
                            }

                            // Quick Filters for fields marked with filtre = true
                            Repeater {
                                model: backend.filterableFields

                                RowLayout {
                                    required property var modelData
                                    spacing: 6

                                    Label {
                                        text: modelData.name + ":"
                                        color: win.textMuted
                                        font.pixelSize: 12
                                    }

                                    // Date range filter
                                    RowLayout {
                                        visible: modelData.datatype === "Date"
                                        spacing: 4

                                        Rectangle {
                                            Layout.preferredWidth: 104
                                            Layout.preferredHeight: 30
                                            radius: Math.min(4, theme.radius)
                                            color: win.surfaceCard
                                            border.width: 1
                                            border.color: win.borderDefault

                                            TextInput {
                                                id: dateStartField
                                                anchors.fill: parent
                                                anchors.leftMargin: 6
                                                anchors.rightMargin: 6
                                                verticalAlignment: TextInput.AlignVCenter
                                                color: win.textPrimary
                                                font.pixelSize: 12
                                                selectByMouse: true
                                                text: backend.dateFilterStart(modelData.id)
                                                onTextEdited: backend.setDateFilter(modelData.id, text, dateEndField.text)

                                                Label {
                                                    anchors.fill: parent
                                                    verticalAlignment: Text.AlignVCenter
                                                    visible: dateStartField.text === "" && !dateStartField.activeFocus
                                                    text: qsTr("From")
                                                    color: win.textSubtle
                                                    font.pixelSize: 11
                                                }
                                            }
                                        }

                                        Rectangle {
                                            Layout.preferredWidth: 104
                                            Layout.preferredHeight: 30
                                            radius: Math.min(4, theme.radius)
                                            color: win.surfaceCard
                                            border.width: 1
                                            border.color: win.borderDefault

                                            TextInput {
                                                id: dateEndField
                                                anchors.fill: parent
                                                anchors.leftMargin: 6
                                                anchors.rightMargin: 6
                                                verticalAlignment: TextInput.AlignVCenter
                                                color: win.textPrimary
                                                font.pixelSize: 12
                                                selectByMouse: true
                                                text: backend.dateFilterEnd(modelData.id)
                                                onTextEdited: backend.setDateFilter(modelData.id, dateStartField.text, text)

                                                Label {
                                                    anchors.fill: parent
                                                    verticalAlignment: Text.AlignVCenter
                                                    visible: dateEndField.text === "" && !dateEndField.activeFocus
                                                    text: qsTr("To")
                                                    color: win.textSubtle
                                                    font.pixelSize: 11
                                                }
                                            }
                                        }
                                    }

                                    // Value selector pill cycles through All + filterChoices
                                    Rectangle {
                                        visible: modelData.datatype !== "Date"
                                        Layout.preferredHeight: 30
                                        Layout.preferredWidth: Math.max(84, filterPillLbl.implicitWidth + 20)
                                        radius: Math.min(4, theme.radius)
                                        readonly property string currentVal: {
                                            var _ = backend.hasActiveFilters
                                            return backend.fieldFilter(modelData.id)
                                        }
                                        color: currentVal !== "" ? win.surfaceSelected : win.surfaceCard
                                        border.width: 1
                                        border.color: currentVal !== "" ? theme.accent : win.borderDefault

                                        Label {
                                            id: filterPillLbl
                                            anchors.centerIn: parent
                                            text: parent.currentVal === "" ? qsTr("All") : parent.currentVal
                                            color: parent.currentVal === "" ? win.textSecondary : win.textPrimary
                                            font.pixelSize: 12
                                        }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler {
                                            onTapped: {
                                                var opts = [""].concat(modelData.filterChoices || [])
                                                var cur = backend.fieldFilter(modelData.id)
                                                var idx = opts.indexOf(cur)
                                                var next = opts[(idx + 1) % opts.length]
                                                backend.setFieldFilter(modelData.id, next)
                                            }
                                        }
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }

                            // Active AI filter pill when table is filtered by Text-to-SQL
                            Rectangle {
                                id: aiFilterPill
                                objectName: "aiFilterPill"
                                visible: backend.aiFilterActive
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: Math.min(260, aiFilterPillRow.implicitWidth + 16)
                                radius: Math.min(4, theme.radius)
                                color: win.surfaceSelected
                                border.width: 1
                                border.color: theme.accent

                                RowLayout {
                                    id: aiFilterPillRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    spacing: 6

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("AI filter (%1)").arg(backend.aiFilterCount)
                                        color: win.textPrimary
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }

                                    Label {
                                        text: "×"
                                        color: win.textMuted
                                        font.pixelSize: 13
                                        font.weight: Font.Bold
                                    }
                                }
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: backend.clearAiFilter() }
                            }

                            // Selection summary pill when records are checked
                            Rectangle {
                                id: selectedCountPill
                                objectName: "selectedCountPill"
                                visible: backend.checkedRecordCount > 0
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: selPillRow.implicitWidth + 16
                                radius: Math.min(4, theme.radius)
                                color: win.surfaceSelected
                                border.width: 1
                                border.color: theme.accent

                                RowLayout {
                                    id: selPillRow
                                    anchors.centerIn: parent
                                    spacing: 6

                                    Label {
                                        text: qsTr("%n selected", "", backend.checkedRecordCount)
                                        color: win.textPrimary
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }

                                    Label {
                                        text: "×"
                                        color: win.textMuted
                                        font.pixelSize: 13
                                        font.weight: Font.Bold
                                    }
                                }
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: backend.clearCheckedRecords() }
                            }

                            Rectangle {
                                visible: backend.hasActiveFilters
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: clearFilterLbl.implicitWidth + 18
                                radius: Math.min(4, theme.radius)
                                color: clearFilterHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                border.width: 1
                                border.color: win.borderStrong

                                Label {
                                    id: clearFilterLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Clear filters")
                                    color: theme.accent
                                    font.pixelSize: 12
                                }
                                HoverHandler { id: clearFilterHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler {
                                    onTapped: {
                                        searchInput.text = ""
                                        backend.clearFilters()
                                    }
                                }
                            }
                        }
                    }

                    // Empty State 2: Table has no fields yet
                    Item {
                        visible: backend.fieldCount === 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 12

                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("This table has no attributes yet.")
                                color: win.textSecondary
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                            }
                            DialogButton {
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("Define attributes")
                                primary: true
                                onClicked: win.openFieldsDialog()
                            }
                        }
                    }

                    // Data Table Grid (Header + Rows + Footer Aggregation)
                    Item {
                        id: dataGridContainer
                        objectName: "dataGridContainer"
                        visible: backend.fieldCount > 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true

                        readonly property int fixedColsWidth: 36 + 44 + 96 + 96
                        readonly property int sumMinFieldWidths: {
                            var flist = backend.fields
                            var sum = 0
                            for (let i = 0; i < flist.length; ++i)
                                sum += Math.max(96, Number(flist[i].contentWidth) || 120)
                            return sum
                        }
                        readonly property int extraWidthPerCol: {
                            var count = backend.fieldCount
                            if (count <= 0)
                                return 0
                            var rem = width - fixedColsWidth - sumMinFieldWidths
                            return rem > 0 ? Math.floor(rem / count) : 0
                        }
                        readonly property int extraWidthRemainder: {
                            var count = backend.fieldCount
                            if (count <= 0)
                                return 0
                            var rem = width - fixedColsWidth - sumMinFieldWidths
                            return rem > 0 ? (rem - extraWidthPerCol * count) : 0
                        }
                        readonly property int totalGridWidth: {
                            var count = backend.fieldCount
                            return fixedColsWidth + sumMinFieldWidths + extraWidthPerCol * count + extraWidthRemainder
                        }

                        function columnWidthAt(idx) {
                            var flist = backend.fields
                            if (idx < 0 || idx >= flist.length)
                                return 120
                            var baseW = Math.max(96, Number(flist[idx].contentWidth) || 120)
                            return baseW + extraWidthPerCol + (idx + 1 === flist.length ? extraWidthRemainder : 0)
                        }

                        Flickable {
                            id: horizFlick
                            objectName: "horizFlick"
                            anchors.fill: parent
                            contentWidth: Math.max(parent.width, parent.totalGridWidth)
                            contentHeight: parent.height
                            flickableDirection: Flickable.HorizontalFlick
                            boundsBehavior: Flickable.StopAtBounds
                            clip: true

                            ScrollBar.horizontal: ScrollBar {
                                id: horizScrollBar
                                objectName: "horizScrollBar"
                                policy: horizFlick.contentWidth > horizFlick.width ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                                height: 8
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                            }

                            WheelHandler {
                                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                                onWheel: (event) => {
                                    var dx = event.angleDelta.x
                                    if (dx === 0 && (event.modifiers & Qt.ShiftModifier))
                                        dx = event.angleDelta.y
                                    if (dx !== 0 && horizFlick.contentWidth > horizFlick.width) {
                                        let maxScroll = horizFlick.contentWidth - horizFlick.width
                                        horizFlick.contentX = Math.max(0, Math.min(maxScroll, horizFlick.contentX - dx))
                                        event.accepted = true
                                    } else {
                                        event.accepted = false
                                    }
                                }
                            }

                            ColumnLayout {
                                width: horizFlick.contentWidth
                                height: horizFlick.height
                                spacing: 0

                                // Column Header Row
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 40
                                    color: win.surfaceSidebar

                                    Rectangle {
                                        anchors.bottom: parent.bottom
                                        width: parent.width
                                        height: 1
                                        color: win.borderSubtle
                                    }

                                    Row {
                                        anchors.fill: parent

                                        // Select-all Checkbox Column
                                        Item {
                                            width: 36
                                            height: parent.height

                                            Rectangle {
                                                id: headerSelectAllBox
                                                objectName: "headerSelectAllBox"
                                                anchors.centerIn: parent
                                                width: 16
                                                height: 16
                                                radius: Math.min(3, theme.radius)
                                                color: (backend.allVisibleChecked || backend.checkedRecordCount > 0)
                                                    ? theme.accent
                                                    : win.surfaceInput
                                                border.width: 1
                                                border.color: (backend.allVisibleChecked || backend.checkedRecordCount > 0 || hdrCheckHover.hovered)
                                                    ? theme.accent
                                                    : win.borderStrong

                                                Label {
                                                    anchors.centerIn: parent
                                                    visible: backend.allVisibleChecked || backend.checkedRecordCount > 0
                                                    text: backend.allVisibleChecked ? "✓" : "−"
                                                    color: theme.accentForeground
                                                    font.pixelSize: 10
                                                    font.weight: Font.Bold
                                                }
                                            }
                                            HoverHandler { id: hdrCheckHover; cursorShape: Qt.PointingHandCursor }
                                            TapHandler {
                                                enabled: backend.recordCount > 0
                                                onTapped: backend.toggleAllVisibleChecked()
                                            }
                                        }

                                        // # Column
                                        Item {
                                            width: 44
                                            height: parent.height
                                            Label {
                                                anchors.centerIn: parent
                                                text: "#"
                                                color: win.textMuted
                                                font.pixelSize: 12
                                                font.weight: Font.DemiBold
                                            }
                                        }

                                        // Dynamic Field Columns
                                        Repeater {
                                            model: backend.fields

                                            Rectangle {
                                                required property var modelData
                                                required property int index
                                                width: dataGridContainer.columnWidthAt(index)
                                                height: 40
                                                color: colHeaderHover.hovered ? win.surfaceHover : "transparent"

                                                RowLayout {
                                                    anchors.fill: parent
                                                    anchors.leftMargin: 10
                                                    anchors.rightMargin: 10
                                                    spacing: 4

                                                    Label {
                                                        Layout.fillWidth: true
                                                        text: modelData.name + (modelData.obligatoire ? " *" : "")
                                                        color: backend.sortFieldId === modelData.id ? theme.accent : win.textSecondary
                                                        font.pixelSize: 12
                                                        font.weight: Font.DemiBold
                                                        horizontalAlignment: (modelData.datatype === "Number" || modelData.datatype === "Euros" || modelData.datatype === "Formula")
                                                            ? Text.AlignRight
                                                            : Text.AlignLeft
                                                        elide: Text.ElideRight
                                                    }

                                                    Label {
                                                        visible: backend.sortFieldId === modelData.id
                                                        text: backend.sortAscending ? "△" : "▽"
                                                        color: theme.accent
                                                        font.pixelSize: 10
                                                    }
                                                }

                                                HoverHandler { id: colHeaderHover; cursorShape: Qt.PointingHandCursor }
                                                TapHandler { onTapped: backend.toggleSort(modelData.id) }
                                            }
                                        }

                                        // Updated At Column
                                        Rectangle {
                                            width: 96
                                            height: 40
                                            color: updHeaderHover.hovered ? win.surfaceHover : "transparent"

                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 8
                                                anchors.rightMargin: 8
                                                spacing: 4

                                                Label {
                                                    Layout.fillWidth: true
                                                    text: qsTr("Updated")
                                                    color: backend.sortFieldId === 0 ? theme.accent : win.textMuted
                                                    font.pixelSize: 12
                                                    font.weight: Font.DemiBold
                                                    elide: Text.ElideRight
                                                }
                                                Label {
                                                    visible: backend.sortFieldId === 0
                                                    text: backend.sortAscending ? "△" : "▽"
                                                    color: theme.accent
                                                    font.pixelSize: 10
                                                }
                                            }
                                            HoverHandler { id: updHeaderHover; cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: backend.toggleSort(0) }
                                        }

                                        // Actions Column Header
                                        Item {
                                            width: 96
                                            height: 40
                                        }
                                    }
                                }

                                // Records ListView
                                ListView {
                                    id: recordsListView
                                    objectName: "recordsListView"
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    model: backend.records

                                    readonly property int rowHeight: win.tableHasImageField ? 52 : 42

                                    ScrollBar.vertical: ScrollBar {
                                        policy: ScrollBar.AsNeeded
                                    }

                                    Label {
                                        anchors.centerIn: parent
                                        visible: backend.recordCount === 0
                                        text: backend.hasActiveFilters
                                            ? qsTr("No records match the active filters.")
                                            : qsTr("No records yet. Press Space to add one.")
                                        color: win.textMuted
                                        font.pixelSize: 14
                                    }

                                    delegate: Item {
                                        id: rowDelegate
                                        required property var modelData
                                        required property int index
                                        width: recordsListView.width
                                        height: recordsListView.rowHeight

                                        readonly property int rowIdx: index
                                        readonly property bool isSelected: index === backend.selectedRowIndex
                                        readonly property bool isChecked: {
                                            var _ = backend.checkedRecordCount
                                            return backend.isRecordChecked(modelData.recordIndex)
                                        }

                                        Rectangle {
                                            anchors.fill: parent
                                            color: parent.isSelected
                                                ? win.surfaceSelected
                                                : (rowHover.hovered ? win.surfaceHover : (index % 2 === 1 ? win.surfaceAlt : win.surfaceBase))

                                            Rectangle {
                                                visible: rowDelegate.isSelected
                                                anchors.left: parent.left
                                                anchors.top: parent.top
                                                anchors.bottom: parent.bottom
                                                width: 3
                                                color: theme.accent
                                            }

                                            Rectangle {
                                                anchors.bottom: parent.bottom
                                                width: parent.width
                                                height: 1
                                                color: win.surfaceCard
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                onClicked: backend.selectedRowIndex = index
                                                onDoubleClicked: {
                                                    backend.selectedRowIndex = index
                                                    win.openRecordDialog(modelData.recordIndex)
                                                }
                                            }

                                            Row {
                                                anchors.fill: parent

                                                // Selection Checkbox Cell
                                                Item {
                                                    width: 36
                                                    height: parent.height

                                                    Rectangle {
                                                        objectName: "rowSelectCheck_" + rowDelegate.rowIdx
                                                        anchors.centerIn: parent
                                                        width: 16
                                                        height: 16
                                                        radius: Math.min(3, theme.radius)
                                                        color: rowDelegate.isChecked ? theme.accent : win.surfaceInput
                                                        border.width: 1
                                                        border.color: (rowDelegate.isChecked || rowCheckHover.hovered)
                                                            ? theme.accent
                                                            : win.borderStrong

                                                        Label {
                                                            anchors.centerIn: parent
                                                            visible: rowDelegate.isChecked
                                                            text: "✓"
                                                            color: theme.accentForeground
                                                            font.pixelSize: 10
                                                            font.weight: Font.Bold
                                                        }
                                                    }
                                                    HoverHandler { id: rowCheckHover; cursorShape: Qt.PointingHandCursor }
                                                    MouseArea {
                                                        anchors.fill: parent
                                                        cursorShape: Qt.PointingHandCursor
                                                        onClicked: (mouse) => {
                                                            mouse.accepted = true
                                                            backend.toggleRecordChecked(modelData.recordIndex)
                                                        }
                                                    }
                                                }

                                                // # Index Cell
                                                Item {
                                                    width: 44
                                                    height: parent.height
                                                    Label {
                                                        anchors.centerIn: parent
                                                        text: String(modelData.recordIndex)
                                                        color: win.textSubtle
                                                        font.pixelSize: 12
                                                        font.family: "monospace"
                                                    }
                                                }

                                                // Record Value Cells
                                                Repeater {
                                                    model: modelData.cells

                                                    Item {
                                                        required property var modelData
                                                        required property int index
                                                        width: dataGridContainer.columnWidthAt(index)
                                                        height: parent.height

                                                        // Status Pill Badge
                                                        Rectangle {
                                                            visible: modelData.datatype === "Status" && modelData.rawValue !== ""
                                                            anchors.verticalCenter: parent.verticalCenter
                                                            anchors.left: parent.left
                                                            anchors.leftMargin: 10
                                                            height: 22
                                                            width: Math.min(parent.width - 16, statusCellLbl.implicitWidth + 16)
                                                            radius: Math.min(4, theme.radius)
                                                            color: modelData.badgeColor !== "" ? modelData.badgeColor : "#4b5563"

                                                            Label {
                                                                id: statusCellLbl
                                                                anchors.centerIn: parent
                                                                width: parent.width - 12
                                                                text: modelData.rawValue
                                                                color: "white"
                                                                font.pixelSize: 11
                                                                font.weight: Font.DemiBold
                                                                horizontalAlignment: Text.AlignHCenter
                                                                elide: Text.ElideRight
                                                            }
                                                        }

                                                        // Yes / No Badge
                                                        Rectangle {
                                                            visible: modelData.datatype === "YesNo" && modelData.rawValue !== ""
                                                            anchors.verticalCenter: parent.verticalCenter
                                                            anchors.left: parent.left
                                                            anchors.leftMargin: 10
                                                            height: 22
                                                            width: yesNoLbl.implicitWidth + 14
                                                            radius: Math.min(4, theme.radius)
                                                            readonly property bool isYes: modelData.rawValue === "true"
                                                            color: isYes ? win.successBg : win.surfaceCard
                                                            border.width: 1
                                                            border.color: isYes ? win.successBorder : win.borderDefault

                                                            Label {
                                                                id: yesNoLbl
                                                                anchors.centerIn: parent
                                                                text: parent.isYes ? qsTr("Yes") : qsTr("No")
                                                                color: parent.isYes ? win.successText : win.textMuted
                                                                font.pixelSize: 11
                                                                font.weight: Font.DemiBold
                                                            }
                                                        }

                                                        // Image Thumbnail (click to zoom)
                                                        Rectangle {
                                                            objectName: "gridImageThumb_" + rowDelegate.rowIdx + "_" + index
                                                            visible: modelData.datatype === "Image" && modelData.imageUrl !== ""
                                                            anchors.verticalCenter: parent.verticalCenter
                                                            anchors.left: parent.left
                                                            anchors.leftMargin: 10
                                                            width: 40
                                                            height: 40
                                                            radius: Math.min(4, theme.radius)
                                                            color: win.surfaceCard
                                                            border.width: 1
                                                            border.color: imgThumbHover.hovered ? theme.accent : win.borderDefault
                                                            clip: true

                                                            Image {
                                                                anchors.fill: parent
                                                                anchors.margins: 1
                                                                source: modelData.imageUrl
                                                                sourceSize.width: 80
                                                                sourceSize.height: 80
                                                                fillMode: Image.PreserveAspectCrop
                                                                smooth: true
                                                                mipmap: true
                                                                asynchronous: false
                                                            }

                                                            HoverHandler {
                                                                id: imgThumbHover
                                                                cursorShape: Qt.PointingHandCursor
                                                            }

                                                            MouseArea {
                                                                anchors.fill: parent
                                                                cursorShape: Qt.PointingHandCursor
                                                                onClicked: (mouse) => {
                                                                    mouse.accepted = true
                                                                    backend.selectedRowIndex = rowDelegate.rowIdx
                                                                    win.openImagePreview(modelData.imageUrl, modelData.imageName, modelData.imageWidth, modelData.imageHeight, modelData.name)
                                                                }
                                                            }
                                                        }

                                                        // File Attachment Chip (click to open)
                                                        Rectangle {
                                                            objectName: "gridFileChip_" + rowDelegate.rowIdx + "_" + index
                                                            visible: modelData.datatype === "File" && modelData.fileName !== ""
                                                            anchors.verticalCenter: parent.verticalCenter
                                                            anchors.left: parent.left
                                                            anchors.leftMargin: 10
                                                            height: 26
                                                            width: Math.min(parent.width - 20, fileChipRow.implicitWidth + 14)
                                                            radius: Math.min(4, theme.radius)
                                                            color: fileChipHover.hovered ? win.surfaceHover : win.surfaceCard
                                                            border.width: 1
                                                            border.color: fileChipHover.hovered ? theme.accent : win.borderDefault

                                                            RowLayout {
                                                                id: fileChipRow
                                                                anchors.fill: parent
                                                                anchors.leftMargin: 5
                                                                anchors.rightMargin: 8
                                                                spacing: 6

                                                                Rectangle {
                                                                    implicitWidth: fileExtLbl.implicitWidth + 10
                                                                    implicitHeight: 18
                                                                    Layout.preferredWidth: fileExtLbl.implicitWidth + 10
                                                                    Layout.preferredHeight: 18
                                                                    radius: Math.min(3, theme.radius)
                                                                    color: win.fileBadgeColor(modelData.fileExt)

                                                                    Label {
                                                                        id: fileExtLbl
                                                                        anchors.centerIn: parent
                                                                        text: modelData.fileExt || "FILE"
                                                                        color: "white"
                                                                        font.pixelSize: 9
                                                                        font.weight: Font.Bold
                                                                        font.family: "monospace"
                                                                    }
                                                                }

                                                                Label {
                                                                    Layout.fillWidth: true
                                                                    text: modelData.fileName
                                                                    color: fileChipHover.hovered ? win.textPrimary : win.textSecondary
                                                                    font.pixelSize: 12
                                                                    elide: Text.ElideMiddle
                                                                }
                                                            }

                                                            HoverHandler {
                                                                id: fileChipHover
                                                                cursorShape: Qt.PointingHandCursor
                                                            }

                                                            MouseArea {
                                                                anchors.fill: parent
                                                                cursorShape: Qt.PointingHandCursor
                                                                onClicked: (mouse) => {
                                                                    mouse.accepted = true
                                                                    backend.selectedRowIndex = rowDelegate.rowIdx
                                                                    backend.openBlobAttachment(modelData.rawValue)
                                                                }
                                                            }
                                                        }

                                                        // Standard / Numeric / Stars / Euros Text Cell
                                                        Label {
                                                            visible: modelData.datatype !== "Status" && modelData.datatype !== "YesNo"
                                                                && (modelData.datatype !== "Image" || modelData.imageUrl === "")
                                                                && (modelData.datatype !== "File" || modelData.fileName === "")
                                                            anchors.fill: parent
                                                            anchors.leftMargin: 10
                                                            anchors.rightMargin: 10
                                                            verticalAlignment: Text.AlignVCenter
                                                            horizontalAlignment: (modelData.datatype === "Number" || modelData.datatype === "Euros" || modelData.datatype === "Formula")
                                                                ? Text.AlignRight
                                                                : Text.AlignLeft
                                                            color: modelData.datatype === "Formula"
                                                                ? theme.accent
                                                                : (modelData.datatype === "Stars" ? win.starColor : win.textPrimary)
                                                            font.pixelSize: 13
                                                            font.weight: modelData.datatype === "Formula" ? Font.DemiBold : Font.Normal
                                                            elide: Text.ElideRight
                                                            text: (modelData.datatype === "Image" || modelData.datatype === "File") ? "—"
                                                                : win.formatCellDisplay(modelData.datatype, modelData.rawValue, modelData.isNumeric, modelData.numericValue)
                                                        }
                                                    }
                                                }

                                                // Updated Timestamp Cell
                                                Item {
                                                    width: 96
                                                    height: parent.height
                                                    Label {
                                                        anchors.fill: parent
                                                        anchors.leftMargin: 8
                                                        anchors.rightMargin: 8
                                                        verticalAlignment: Text.AlignVCenter
                                                        text: modelData.updatedAt.slice(5)
                                                        color: win.textMuted
                                                        font.pixelSize: 11
                                                        font.family: "monospace"
                                                        elide: Text.ElideRight
                                                    }
                                                }

                                                // Row Edit / Delete Actions
                                                Row {
                                                    width: 96
                                                    height: parent.height
                                                    spacing: 4
                                                    leftPadding: 4

                                                    Rectangle {
                                                        anchors.verticalCenter: parent.verticalCenter
                                                        height: 26
                                                        width: editRowLbl.implicitWidth + 14
                                                        radius: Math.min(4, theme.radius)
                                                        color: editRowHover.hovered ? win.surfaceButtonHover : win.surfaceCard
                                                        border.width: 1
                                                        border.color: win.borderDefault

                                                        Label {
                                                            id: editRowLbl
                                                            anchors.centerIn: parent
                                                            text: qsTr("Edit")
                                                            color: win.textSecondary
                                                            font.pixelSize: 11
                                                        }
                                                        HoverHandler { id: editRowHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler {
                                                            onTapped: {
                                                                backend.selectedRowIndex = index
                                                                win.openRecordDialog(modelData.recordIndex)
                                                            }
                                                        }
                                                    }

                                                    Rectangle {
                                                        anchors.verticalCenter: parent.verticalCenter
                                                        height: 26
                                                        width: 26
                                                        radius: Math.min(4, theme.radius)
                                                        color: delRowHover.hovered ? win.dangerBgHover : win.surfaceCard
                                                        border.width: 1
                                                        border.color: delRowHover.hovered ? win.dangerBorder : win.borderDefault

                                                        Label {
                                                            anchors.centerIn: parent
                                                            text: "×"
                                                            color: delRowHover.hovered ? win.dangerText : win.textMuted
                                                            font.pixelSize: 13
                                                        }
                                                        HoverHandler { id: delRowHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler {
                                                            onTapped: {
                                                                backend.selectedRowIndex = index
                                                                win.deleteRecordConfirmVisible = true
                                                            }
                                                        }
                                                    }
                                                }
                                            }

                                            HoverHandler { id: rowHover }
                                        }
                                    }
                                }

                                // Sticky Footer Aggregation Row (Sum / Average)
                                Rectangle {
                                    visible: backend.hasFooterRow && backend.recordCount > 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 40
                                    color: win.surfaceSidebar

                                    Rectangle {
                                        anchors.top: parent.top
                                        width: parent.width
                                        height: 1
                                        color: win.surfaceButtonHover
                                    }

                                    Row {
                                        anchors.fill: parent

                                        Item {
                                            width: 36
                                            height: parent.height
                                        }

                                        Item {
                                            width: 44
                                            height: parent.height
                                            Label {
                                                anchors.centerIn: parent
                                                text: "∑"
                                                color: theme.accent
                                                font.pixelSize: 13
                                                font.weight: Font.Bold
                                            }
                                        }

                                        Repeater {
                                            model: backend.fields

                                            Item {
                                                required property var modelData
                                                required property int index
                                                width: dataGridContainer.columnWidthAt(index)
                                                height: 40

                                                Label {
                                                    visible: modelData.hasFooter
                                                    anchors.fill: parent
                                                    anchors.leftMargin: 10
                                                    anchors.rightMargin: 10
                                                    verticalAlignment: Text.AlignVCenter
                                                    horizontalAlignment: (modelData.datatype === "Number" || modelData.datatype === "Euros" || modelData.datatype === "Formula")
                                                        ? Text.AlignRight
                                                        : Text.AlignLeft
                                                    color: theme.accent
                                                    font.pixelSize: 11
                                                    font.weight: Font.DemiBold
                                                    elide: Text.ElideRight
                                                    text: win.formatFooterDisplay(modelData)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // --- Drop Area for CSV or SQLite files ---
        DropArea {
            id: fileDropArea
            anchors.fill: parent
            enabled: !win.overlayOpen
            onEntered: (drag) => {
                drag.accepted = drag.hasUrls && drag.urls.length > 0
            }
            onDropped: (drop) => {
                if (backend.handleDroppedUrls(drop.urls))
                    drop.accept(Qt.CopyAction)
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: 10
                visible: fileDropArea.containsDrag
                color: win.scrimColor
                border.color: theme.accent
                border.width: 2
                radius: theme.radius

                Label {
                    anchors.centerIn: parent
                    text: qsTr("Drop a CSV file to import or a SQLite database to open")
                    color: theme.accent
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                }
            }
        }

        // --- Dialog 1: Create / Edit Table ---
        Rectangle {
            visible: win.tableDialogVisible
            anchors.fill: parent
            color: win.scrimColor

            MouseArea {
                anchors.fill: parent
                onClicked: win.tableDialogVisible = false
            }

            DialogPanel {
                anchors.centerIn: parent
                width: 420
                height: tableDlgCol.implicitHeight + 48

                MouseArea { anchors.fill: parent }

                ColumnLayout {
                    id: tableDlgCol
                    anchors.centerIn: parent
                    width: parent.width - 48
                    spacing: 14

                    Label {
                        text: win.editingTableId > 0 ? qsTr("Edit table") : qsTr("New table")
                        color: win.textPrimary
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            text: qsTr("Table name")
                            color: win.textSecondary
                            font.pixelSize: 12
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            radius: Math.min(4, theme.radius)
                            color: win.surfaceInput
                            border.width: tableNameInput.activeFocus ? 2 : 1
                            border.color: tableNameInput.activeFocus ? theme.accent : win.borderStrong

                            TextInput {
                                id: tableNameInput
                                objectName: "tableNameInput"
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                verticalAlignment: TextInput.AlignVCenter
                                color: win.textPrimary
                                font.pixelSize: 14
                                selectByMouse: true
                                text: win.tableDialogName
                                onTextEdited: win.tableDialogName = text
                                Keys.onReturnPressed: win.submitTableDialog()
                                Keys.onEnterPressed: win.submitTableDialog()
                            }
                        }
                    }

                    // LIFO Checkbox
                    RowLayout {
                        spacing: 10
                        Rectangle {
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            radius: Math.min(4, theme.radius)
                            color: win.tableDialogLifo ? theme.accent : win.surfaceCard
                            border.width: 1
                            border.color: win.tableDialogLifo ? theme.accent : win.borderStrong

                            Label {
                                anchors.centerIn: parent
                                visible: win.tableDialogLifo
                                text: "✓"
                                color: theme.accentForeground
                                font.pixelSize: 13
                                font.weight: Font.Bold
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.tableDialogLifo = !win.tableDialogLifo }
                        }
                        Label {
                            text: qsTr("Newest records first (LIFO)")
                            color: win.textSecondary
                            font.pixelSize: 13
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Item { Layout.fillWidth: true }
                        DialogButton {
                            text: qsTr("Cancel")
                            onClicked: win.tableDialogVisible = false
                        }
                        DialogButton {
                            text: qsTr("Save")
                            primary: true
                            onClicked: win.submitTableDialog()
                        }
                    }
                }
            }
        }

        // --- Dialog 2: Manage Table Attributes (Fields) ---
        Rectangle {
            visible: win.fieldsDialogVisible
            anchors.fill: parent
            color: win.scrimColor

            MouseArea {
                anchors.fill: parent
                onClicked: win.fieldsDialogVisible = false
            }

            DialogPanel {
                id: fieldsDialogPanel
                objectName: "fieldsDialogPanel"
                anchors.centerIn: parent
                width: Math.min(820, parent.width - 64)
                height: Math.min(620, parent.height - 48)

                MouseArea { anchors.fill: parent }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 24
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Attributes for \"%1\"").arg(backend.currentTableName)
                            color: win.textPrimary
                            font.pixelSize: 17
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        DialogButton {
                            text: qsTr("Close")
                            onClicked: win.fieldsDialogVisible = false
                        }
                    }

                    // Existing Attributes List
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceSidebar
                        border.width: 1
                        border.color: win.surfaceButtonHover

                        ListView {
                            id: schemaFieldsList
                            anchors.fill: parent
                            anchors.margins: 6
                            clip: true
                            spacing: 4
                            model: backend.fields

                            Label {
                                anchors.centerIn: parent
                                visible: backend.fieldCount === 0
                                text: qsTr("No attributes yet. Add one below.")
                                color: win.textMuted
                                font.pixelSize: 13
                            }

                            delegate: Rectangle {
                                required property var modelData
                                required property int index
                                width: schemaFieldsList.width
                                height: 40
                                radius: Math.min(4, theme.radius)
                                color: win.editingFieldId === modelData.id ? win.surfaceSelected : win.surfaceCard
                                border.width: win.editingFieldId === modelData.id ? 1 : 0
                                border.color: theme.accent

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 8

                                    Label {
                                        text: String(index + 1) + "."
                                        color: win.textSubtle
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                    }

                                    Label {
                                        text: modelData.name
                                        color: win.textPrimary
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                    }

                                    Rectangle {
                                        Layout.preferredHeight: 20
                                        Layout.preferredWidth: dtypeBadge.implicitWidth + 12
                                        radius: Math.min(4, theme.radius)
                                        color: win.surfaceButtonHover
                                        Label {
                                            id: dtypeBadge
                                            anchors.centerIn: parent
                                            text: win.datatypeLabel(modelData.datatype)
                                            color: theme.accent
                                            font.pixelSize: 11
                                        }
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: {
                                            var tags = []
                                            if (modelData.items !== "") tags.push("= " + modelData.items)
                                            if (modelData.obligatoire) tags.push(qsTr("Required"))
                                            if (modelData.filtre) tags.push(qsTr("Filter"))
                                            if (modelData.operation !== "") tags.push(modelData.operation === "Average" ? qsTr("Average") : qsTr("Sum"))
                                            return tags.join(" · ")
                                        }
                                        color: win.textMuted
                                        font.pixelSize: 11
                                        elide: Text.ElideRight
                                    }

                                    // Move Up / Down
                                    Rectangle {
                                        Layout.preferredWidth: 24; Layout.preferredHeight: 24
                                        radius: Math.min(4, theme.radius)
                                        color: win.surfaceButton
                                        enabled: index > 0
                                        opacity: enabled ? 1.0 : 0.4
                                        Label { anchors.centerIn: parent; text: "↑"; color: win.textPrimary; font.pixelSize: 12 }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: backend.moveField(modelData.id, -1) }
                                    }
                                    Rectangle {
                                        Layout.preferredWidth: 24; Layout.preferredHeight: 24
                                        radius: Math.min(4, theme.radius)
                                        color: win.surfaceButton
                                        enabled: index + 1 < backend.fieldCount
                                        opacity: enabled ? 1.0 : 0.4
                                        Label { anchors.centerIn: parent; text: "↓"; color: win.textPrimary; font.pixelSize: 12 }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: backend.moveField(modelData.id, 1) }
                                    }

                                    // Edit Field
                                    Rectangle {
                                        Layout.preferredHeight: 24
                                        Layout.preferredWidth: editFldLbl.implicitWidth + 14
                                        radius: Math.min(4, theme.radius)
                                        color: win.surfaceButton
                                        Label { id: editFldLbl; anchors.centerIn: parent; text: qsTr("Edit"); color: win.textPrimary; font.pixelSize: 11 }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: win.startEditField(modelData) }
                                    }

                                    // Delete Field
                                    Rectangle {
                                        Layout.preferredWidth: 24; Layout.preferredHeight: 24
                                        radius: Math.min(4, theme.radius)
                                        color: win.dangerBg
                                        Label { anchors.centerIn: parent; text: "×"; color: win.dangerText; font.pixelSize: 13 }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: backend.deleteField(modelData.id) }
                                    }
                                }
                            }
                        }
                    }

                    // Add / Update Attribute Form
                    Rectangle {
                        id: fieldFormBox
                        objectName: "fieldFormBox"
                        Layout.fillWidth: true
                        implicitHeight: fieldFormCol.implicitHeight + 24
                        Layout.preferredHeight: fieldFormCol.implicitHeight + 24
                        Layout.minimumHeight: fieldFormCol.implicitHeight + 24
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceSidebar
                        border.width: 1
                        border.color: win.surfaceButtonHover

                        ColumnLayout {
                            id: fieldFormCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 10

                            Label {
                                text: win.editingFieldId > 0 ? qsTr("Update attribute") : qsTr("New attribute")
                                color: theme.accent
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }

                            // Datatype selector chips
                            Flow {
                                Layout.fillWidth: true
                                spacing: 6

                                Repeater {
                                    model: win.datatypesModel

                                    Rectangle {
                                        required property var modelData
                                        height: 26
                                        width: dtChipLbl.implicitWidth + 16
                                        radius: Math.min(4, theme.radius)
                                        readonly property bool active: win.fieldFormDatatype === modelData.code
                                        color: active ? theme.accent : win.surfaceButton
                                        border.width: 1
                                        border.color: active ? theme.accent : win.borderDefault

                                        Label {
                                            id: dtChipLbl
                                            anchors.centerIn: parent
                                            text: modelData.label
                                            color: parent.active ? theme.accentForeground : win.textSecondary
                                            font.pixelSize: 11
                                            font.weight: parent.active ? Font.DemiBold : Font.Normal
                                        }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler {
                                            onTapped: {
                                                win.fieldFormDatatype = modelData.code
                                                if (modelData.code === "Relation" && win.relationTargetTable === "") {
                                                    let tlist = backend.tables
                                                    for (let i = 0; i < tlist.length; ++i) {
                                                        if (tlist[i].id !== backend.currentTableId) {
                                                            win.setRelationTarget(tlist[i].name, "")
                                                            break
                                                        }
                                                    }
                                                    if (win.relationTargetTable === "" && tlist.length > 0)
                                                        win.setRelationTarget(tlist[0].name, "")
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                // Attribute Name Input
                                Rectangle {
                                    Layout.preferredWidth: 220
                                    implicitHeight: 34
                                    Layout.preferredHeight: 34
                                    radius: Math.min(4, theme.radius)
                                    color: win.surfaceInput
                                    border.width: fieldNameInput.activeFocus ? 2 : 1
                                    border.color: fieldNameInput.activeFocus ? theme.accent : win.borderDefault

                                    TextInput {
                                        id: fieldNameInput
                                        objectName: "fieldNameInput"
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        verticalAlignment: TextInput.AlignVCenter
                                        color: win.textPrimary
                                        font.pixelSize: 13
                                        selectByMouse: true
                                        text: win.fieldFormName
                                        onTextEdited: win.fieldFormName = text
                                        Keys.onReturnPressed: win.submitFieldForm()
                                        Keys.onEnterPressed: win.submitFieldForm()

                                        Label {
                                            anchors.fill: parent
                                            verticalAlignment: Text.AlignVCenter
                                            visible: fieldNameInput.text === "" && !fieldNameInput.activeFocus
                                            text: qsTr("Attribute name")
                                            color: win.textSubtle
                                            font.pixelSize: 12
                                        }
                                    }
                                }

                                // Parameters / Options Input (for List, Status, Formula)
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    Layout.preferredHeight: 34
                                    radius: Math.min(4, theme.radius)
                                    color: win.surfaceInput
                                    border.width: fieldItemsInput.activeFocus ? 2 : 1
                                    border.color: fieldItemsInput.activeFocus ? theme.accent : win.borderDefault

                                    TextInput {
                                        id: fieldItemsInput
                                        objectName: "fieldItemsInput"
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        verticalAlignment: TextInput.AlignVCenter
                                        color: win.textPrimary
                                        font.pixelSize: 13
                                        selectByMouse: true
                                        text: win.fieldFormItems
                                        onTextEdited: win.fieldFormItems = text
                                        Keys.onReturnPressed: win.submitFieldForm()
                                        Keys.onEnterPressed: win.submitFieldForm()

                                        Label {
                                            anchors.fill: parent
                                            verticalAlignment: Text.AlignVCenter
                                            visible: fieldItemsInput.text === "" && !fieldItemsInput.activeFocus
                                            text: {
                                                if (win.fieldFormDatatype === "List")
                                                    return qsTr("Options: Todo, Doing, Done")
                                                if (win.fieldFormDatatype === "Status")
                                                    return qsTr("Status: Open:blue, Closed:green")
                                                if (win.fieldFormDatatype === "Relation")
                                                    return qsTr("Relation: Table:Attribute (e.g. Clients:name)")
                                                if (win.fieldFormDatatype === "Formula")
                                                    return qsTr("Formula: [Qty] * [Unit Price]")
                                                return qsTr("Optional parameters")
                                            }
                                            color: win.textSubtle
                                            font.pixelSize: 12
                                        }
                                    }
                                }
                            }

                            // Relation Target Table & Attribute Picker
                            ColumnLayout {
                                visible: win.fieldFormDatatype === "Relation"
                                Layout.fillWidth: true
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        text: qsTr("Source table:")
                                        color: win.textMuted
                                        font.pixelSize: 12
                                    }

                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Repeater {
                                            model: backend.tables

                                            Rectangle {
                                                required property var modelData
                                                height: 24
                                                width: relTblLbl.implicitWidth + 14
                                                radius: Math.min(4, theme.radius)
                                                readonly property bool active: win.relationTargetTable.toLowerCase() === String(modelData.name).toLowerCase()
                                                color: active ? theme.accent : win.surfaceButton
                                                border.width: 1
                                                border.color: active ? theme.accent : win.borderDefault

                                                Label {
                                                    id: relTblLbl
                                                    anchors.centerIn: parent
                                                    text: modelData.name
                                                    color: parent.active ? theme.accentForeground : win.textSecondary
                                                    font.pixelSize: 11
                                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler { onTapped: win.setRelationTarget(modelData.name, "") }
                                            }
                                        }
                                    }
                                }

                                RowLayout {
                                    visible: win.relationTargetFieldNames.length > 0
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        text: qsTr("Display attribute:")
                                        color: win.textMuted
                                        font.pixelSize: 12
                                    }

                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Repeater {
                                            model: win.relationTargetFieldNames

                                            Rectangle {
                                                required property string modelData
                                                height: 24
                                                width: relFldLbl.implicitWidth + 14
                                                radius: Math.min(4, theme.radius)
                                                readonly property bool active: win.relationTargetField.toLowerCase() === modelData.toLowerCase()
                                                color: active ? win.surfaceSelected : win.surfaceCard
                                                border.width: 1
                                                border.color: active ? theme.accent : win.borderDefault

                                                Label {
                                                    id: relFldLbl
                                                    anchors.centerIn: parent
                                                    text: modelData
                                                    color: parent.active ? theme.accent : win.textSecondary
                                                    font.pixelSize: 11
                                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler { onTapped: win.setRelationTarget(win.relationTargetTable, modelData) }
                                            }
                                        }
                                    }
                                }
                            }

                            // Flags (Required, Filter, Footer Aggregation, Submit)
                            RowLayout {
                                id: fieldFormFlagsRow
                                objectName: "fieldFormFlagsRow"
                                Layout.fillWidth: true
                                spacing: 14

                                // Required toggle
                                RowLayout {
                                    id: fieldFormRequiredCheck
                                    objectName: "fieldFormRequiredCheck"
                                    spacing: 6
                                    Rectangle {
                                        implicitWidth: 18; implicitHeight: 18
                                        radius: Math.min(4, theme.radius)
                                        color: win.fieldFormObligatoire ? theme.accent : win.surfaceCard
                                        border.width: 1
                                        border.color: win.fieldFormObligatoire ? theme.accent : win.borderStrong
                                        Label {
                                            anchors.centerIn: parent
                                            visible: win.fieldFormObligatoire
                                            text: "✓"
                                            color: theme.accentForeground
                                            font.pixelSize: 11
                                            font.weight: Font.Bold
                                        }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: win.fieldFormObligatoire = !win.fieldFormObligatoire }
                                    }
                                    Label { text: qsTr("Required"); color: win.textSecondary; font.pixelSize: 12 }
                                }

                                // Filter toggle
                                RowLayout {
                                    spacing: 6
                                    Rectangle {
                                        implicitWidth: 18; implicitHeight: 18
                                        radius: Math.min(4, theme.radius)
                                        color: win.fieldFormFiltre ? theme.accent : win.surfaceCard
                                        border.width: 1
                                        border.color: win.fieldFormFiltre ? theme.accent : win.borderStrong
                                        Label {
                                            anchors.centerIn: parent
                                            visible: win.fieldFormFiltre
                                            text: "✓"
                                            color: theme.accentForeground
                                            font.pixelSize: 11
                                            font.weight: Font.Bold
                                        }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: win.fieldFormFiltre = !win.fieldFormFiltre }
                                    }
                                    Label { text: qsTr("Quick filter"); color: win.textSecondary; font.pixelSize: 12 }
                                }

                                // Footer Operation (None / Sum / Average)
                                RowLayout {
                                    visible: win.fieldFormDatatype === "Number" || win.fieldFormDatatype === "Euros"
                                        || win.fieldFormDatatype === "Formula" || win.fieldFormDatatype === "Stars"
                                    spacing: 6

                                    Label { text: qsTr("Footer:"); color: win.textMuted; font.pixelSize: 12 }

                                    Repeater {
                                        model: [
                                            { code: "", label: qsTr("None") },
                                            { code: "Sum", label: qsTr("Sum") },
                                            { code: "Average", label: qsTr("Average") }
                                        ]

                                        Rectangle {
                                            required property var modelData
                                            implicitHeight: 24
                                            implicitWidth: opChipLbl.implicitWidth + 14
                                            height: 24
                                            width: opChipLbl.implicitWidth + 14
                                            radius: Math.min(4, theme.radius)
                                            readonly property bool selected: win.fieldFormOperation === modelData.code
                                            color: selected ? win.surfaceSelected : win.surfaceCard
                                            border.width: 1
                                            border.color: selected ? theme.accent : win.borderDefault

                                            Label {
                                                id: opChipLbl
                                                anchors.centerIn: parent
                                                text: modelData.label
                                                color: parent.selected ? theme.accent : win.textSecondary
                                                font.pixelSize: 11
                                            }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.fieldFormOperation = modelData.code }
                                        }
                                    }
                                }

                                Item { Layout.fillWidth: true }

                                DialogButton {
                                    visible: win.editingFieldId > 0
                                    text: qsTr("Cancel")
                                    onClicked: win.resetFieldForm()
                                }

                                DialogButton {
                                    text: win.editingFieldId > 0 ? qsTr("Update") : qsTr("Add attribute")
                                    primary: true
                                    onClicked: win.submitFieldForm()
                                }
                            }
                        }
                    }
                }
            }
        }

        // --- Dialog 3: Dynamic Record Form (New / Edit Record) ---
        Rectangle {
            id: recordModalOverlay
            objectName: "recordModalOverlay"
            visible: win.recordDialogVisible
            anchors.fill: parent
            color: win.scrimColor

            MouseArea {
                anchors.fill: parent
                onClicked: win.closeRecordDialog()
            }

            DialogPanel {
                id: recordDialogPanel
                objectName: "recordDialogPanel"
                anchors.centerIn: parent
                width: Math.min(640, parent.width - 64)
                height: Math.min(parent.height - 48, Math.max(240, recordFieldsCol.implicitHeight + 148))

                MouseArea { anchors.fill: parent }

                ColumnLayout {
                    id: recordDlgCol
                    anchors.fill: parent
                    anchors.margins: 24
                    spacing: 14

                    Label {
                        Layout.fillWidth: true
                        text: win.editingRecordIndex > 0
                            ? qsTr("Edit record #%1 — %2").arg(win.editingRecordIndex).arg(backend.currentTableName)
                            : qsTr("New record — %1").arg(backend.currentTableName)
                        color: win.textPrimary
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    Flickable {
                        id: recordFlick
                        objectName: "recordFlick"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: recordFieldsCol.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        ColumnLayout {
                            id: recordFieldsCol
                            objectName: "recordFieldsCol"
                            width: recordFlick.width
                            spacing: 12

                            Repeater {
                                id: recordFieldsRepeater
                                model: backend.fields

                                ColumnLayout {
                                    id: fieldDelegate
                                    required property var modelData
                                    required property int index
                                    Layout.fillWidth: true
                                    spacing: 4

                                    readonly property int fieldId: modelData.id
                                    readonly property string fieldKey: String(modelData.id)
                                    readonly property string currentValue: win.recordFormValues[fieldKey] !== undefined
                                        ? String(win.recordFormValues[fieldKey]) : ""

                                    function focusInput() {
                                        if (textInputBox.visible) {
                                            valTextInput.forceActiveFocus()
                                            return true
                                        }
                                        return false
                                    }

                                    RowLayout {
                                        spacing: 6
                                        Label {
                                            text: fieldDelegate.modelData.name + (fieldDelegate.modelData.obligatoire ? " *" : "")
                                            color: win.textSecondary
                                            font.pixelSize: 12
                                            font.weight: Font.DemiBold
                                        }
                                        Label {
                                            text: "(" + win.datatypeLabel(fieldDelegate.modelData.datatype) + ")"
                                            color: win.textSubtle
                                            font.pixelSize: 11
                                        }
                                    }

                                    // Yes / No Switch
                                    RowLayout {
                                        visible: fieldDelegate.modelData.datatype === "YesNo"
                                        spacing: 8

                                        Repeater {
                                            model: [
                                                { val: "true", label: qsTr("Yes") },
                                                { val: "false", label: qsTr("No") }
                                            ]

                                            Rectangle {
                                                required property var modelData
                                                height: 30
                                                width: ynChoiceLbl.implicitWidth + 24
                                                radius: Math.min(4, theme.radius)
                                                readonly property bool active: fieldDelegate.currentValue === modelData.val
                                                color: active ? theme.accent : win.surfaceCard
                                                border.width: 1
                                                border.color: active ? theme.accent : win.borderDefault

                                                Label {
                                                    id: ynChoiceLbl
                                                    anchors.centerIn: parent
                                                    text: modelData.label
                                                    color: parent.active ? theme.accentForeground : win.textSecondary
                                                    font.pixelSize: 12
                                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler { onTapped: win.setRecordFieldValue(fieldDelegate.fieldId, modelData.val) }
                                            }
                                        }
                                    }

                                    // List, Status, or Relation Choice Chips
                                    Flow {
                                        visible: fieldDelegate.modelData.datatype === "List" || fieldDelegate.modelData.datatype === "Status"
                                            || fieldDelegate.modelData.datatype === "Relation"
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Rectangle {
                                            visible: fieldDelegate.modelData.datatype === "Relation" && !fieldDelegate.modelData.obligatoire
                                                && (fieldDelegate.modelData.choices || []).length > 0
                                            height: 28
                                            width: noneRelLbl.implicitWidth + 18
                                            radius: Math.min(4, theme.radius)
                                            readonly property bool active: fieldDelegate.currentValue === ""
                                            color: active ? theme.accent : win.surfaceCard
                                            border.width: 1
                                            border.color: active ? theme.accent : win.borderDefault

                                            Label {
                                                id: noneRelLbl
                                                anchors.centerIn: parent
                                                text: qsTr("None")
                                                color: parent.active ? theme.accentForeground : win.textMuted
                                                font.pixelSize: 12
                                                font.weight: parent.active ? Font.DemiBold : Font.Normal
                                            }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.setRecordFieldValue(fieldDelegate.fieldId, "") }
                                        }

                                        Repeater {
                                            model: fieldDelegate.modelData.choices || []

                                            Rectangle {
                                                required property string modelData
                                                height: 28
                                                width: choiceChipLbl.implicitWidth + 18
                                                radius: Math.min(4, theme.radius)
                                                readonly property bool active: fieldDelegate.currentValue === modelData
                                                color: active ? theme.accent : win.surfaceCard
                                                border.width: 1
                                                border.color: active ? theme.accent : win.borderDefault

                                                Label {
                                                    id: choiceChipLbl
                                                    anchors.centerIn: parent
                                                    text: modelData
                                                    color: parent.active ? theme.accentForeground : win.textSecondary
                                                    font.pixelSize: 12
                                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler { onTapped: win.setRecordFieldValue(fieldDelegate.fieldId, modelData) }
                                            }
                                        }

                                        Label {
                                            visible: fieldDelegate.modelData.datatype === "Relation" && (fieldDelegate.modelData.choices || []).length === 0
                                            text: qsTr("No records found in related table (%1)").arg(fieldDelegate.modelData.items)
                                            color: win.textMuted
                                            font.pixelSize: 12
                                        }
                                    }

                                    // Stars (1..5) Selector
                                    RowLayout {
                                        visible: fieldDelegate.modelData.datatype === "Stars"
                                        spacing: 6

                                        Repeater {
                                            model: 5
                                            Rectangle {
                                                required property int index
                                                width: 34; height: 30
                                                radius: Math.min(4, theme.radius)
                                                readonly property int starNum: index + 1
                                                readonly property bool filled: Number(fieldDelegate.currentValue || 0) >= starNum
                                                color: filled ? win.starBg : win.surfaceCard
                                                border.width: 1
                                                border.color: filled ? win.starColor : win.borderDefault

                                                Label {
                                                    anchors.centerIn: parent
                                                    text: parent.filled ? "★" : "☆"
                                                    color: parent.filled ? win.starColor : win.textMuted
                                                    font.pixelSize: 15
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler { onTapped: win.setRecordFieldValue(fieldDelegate.fieldId, String(starNum)) }
                                            }
                                        }
                                    }

                                    // Formula Read-only Banner
                                    Rectangle {
                                        visible: fieldDelegate.modelData.datatype === "Formula"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 34
                                        radius: Math.min(4, theme.radius)
                                        color: win.surfaceCard
                                        border.width: 1
                                        border.color: win.surfaceButtonHover

                                        Label {
                                            anchors.fill: parent
                                            anchors.leftMargin: 10
                                            verticalAlignment: Text.AlignVCenter
                                            text: qsTr("Calculated automatically: %1").arg(fieldDelegate.modelData.items)
                                            color: theme.accent
                                            font.pixelSize: 12
                                            font.family: "monospace"
                                        }
                                    }

                                    // Image Picker & Thumbnail Preview
                                    Rectangle {
                                        id: imageFieldBox
                                        objectName: "recordImageField_" + fieldDelegate.index
                                        visible: fieldDelegate.modelData.datatype === "Image"
                                        Layout.fillWidth: true
                                        implicitHeight: 84
                                        Layout.preferredHeight: 84
                                        radius: Math.min(4, theme.radius)
                                        color: imgDropArea.containsDrag ? win.dropHighlight : win.surfaceInput
                                        border.width: imgDropArea.containsDrag ? 2 : 1
                                        border.color: imgDropArea.containsDrag ? theme.accent : win.borderDefault

                                        readonly property var info: visible && fieldDelegate.currentValue !== ""
                                            ? backend.blobInfo(fieldDelegate.currentValue)
                                            : ({})
                                        readonly property string imgUrl: info.url ? String(info.url) : ""
                                        readonly property string imgName: info.filename ? String(info.filename) : ""
                                        readonly property int imgW: Number(info.width) || 0
                                        readonly property int imgH: Number(info.height) || 0

                                        DropArea {
                                            id: imgDropArea
                                            anchors.fill: parent
                                            enabled: imageFieldBox.visible
                                            onEntered: (drag) => {
                                                drag.accepted = drag.hasUrls && drag.urls.length > 0
                                            }
                                            onDropped: (drop) => {
                                                if (drop.hasUrls && drop.urls.length > 0) {
                                                    let ref = backend.importImageUrl(drop.urls[0])
                                                    if (ref !== "") {
                                                        win.setRecordFieldValue(fieldDelegate.fieldId, ref)
                                                        drop.accept(Qt.CopyAction)
                                                    }
                                                }
                                            }
                                        }

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 10
                                            spacing: 12

                                            // 64x64 Preview Box (click to zoom or pick)
                                            Rectangle {
                                                Layout.preferredWidth: 64
                                                Layout.preferredHeight: 64
                                                implicitWidth: 64
                                                implicitHeight: 64
                                                radius: Math.min(4, theme.radius)
                                                color: win.surfaceInput
                                                border.width: 1
                                                border.color: formThumbHover.hovered ? theme.accent : win.borderDefault
                                                clip: true

                                                Image {
                                                    visible: imageFieldBox.imgUrl !== ""
                                                    anchors.fill: parent
                                                    anchors.margins: 1
                                                    source: imageFieldBox.imgUrl
                                                    sourceSize.width: 128
                                                    sourceSize.height: 128
                                                    fillMode: Image.PreserveAspectCrop
                                                    smooth: true
                                                    mipmap: true
                                                    asynchronous: false
                                                }

                                                Label {
                                                    visible: imageFieldBox.imgUrl === ""
                                                    anchors.centerIn: parent
                                                    text: qsTr("None")
                                                    color: win.textSubtle
                                                    font.pixelSize: 11
                                                }

                                                HoverHandler {
                                                    id: formThumbHover
                                                    cursorShape: Qt.PointingHandCursor
                                                }
                                                TapHandler {
                                                    onTapped: {
                                                        if (imageFieldBox.imgUrl !== "") {
                                                            win.openImagePreview(imageFieldBox.imgUrl, imageFieldBox.imgName, imageFieldBox.imgW, imageFieldBox.imgH, fieldDelegate.modelData.name)
                                                        } else {
                                                            backend.pickImageDialog(fieldDelegate.fieldId)
                                                        }
                                                    }
                                                }
                                            }

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 6

                                                Label {
                                                    Layout.fillWidth: true
                                                    elide: Text.ElideRight
                                                    text: imageFieldBox.imgUrl !== ""
                                                        ? (imageFieldBox.imgName !== "" ? imageFieldBox.imgName : qsTr("Embedded image"))
                                                          + (imageFieldBox.imgW > 0 && imageFieldBox.imgH > 0
                                                             ? (" · " + imageFieldBox.imgW + "×" + imageFieldBox.imgH) : "")
                                                        : qsTr("Drop an image here or choose a file")
                                                    color: imageFieldBox.imgUrl !== "" ? win.textSecondary : win.textMuted
                                                    font.pixelSize: 12
                                                }

                                                RowLayout {
                                                    spacing: 8

                                                    Rectangle {
                                                        objectName: "recordImagePickBtn_" + fieldDelegate.index
                                                        implicitHeight: 28
                                                        implicitWidth: pickImgLbl.implicitWidth + 18
                                                        Layout.preferredHeight: 28
                                                        Layout.preferredWidth: pickImgLbl.implicitWidth + 18
                                                        radius: Math.min(4, theme.radius)
                                                        color: pickImgHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                                        border.width: 1
                                                        border.color: pickImgHover.hovered ? theme.accent : win.borderStrong

                                                        Label {
                                                            id: pickImgLbl
                                                            anchors.centerIn: parent
                                                            text: imageFieldBox.imgUrl !== "" ? qsTr("Replace…") : qsTr("Choose image…")
                                                            color: win.textPrimary
                                                            font.pixelSize: 12
                                                        }
                                                        HoverHandler { id: pickImgHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler { onTapped: backend.pickImageDialog(fieldDelegate.fieldId) }
                                                    }

                                                    Rectangle {
                                                        visible: imageFieldBox.imgUrl !== ""
                                                        implicitHeight: 28
                                                        implicitWidth: prevImgLbl.implicitWidth + 18
                                                        Layout.preferredHeight: 28
                                                        Layout.preferredWidth: prevImgLbl.implicitWidth + 18
                                                        radius: Math.min(4, theme.radius)
                                                        color: prevImgHover.hovered ? win.surfaceButtonHover : win.surfaceCard
                                                        border.width: 1
                                                        border.color: win.borderDefault

                                                        Label {
                                                            id: prevImgLbl
                                                            anchors.centerIn: parent
                                                            text: qsTr("Preview")
                                                            color: win.textSecondary
                                                            font.pixelSize: 12
                                                        }
                                                        HoverHandler { id: prevImgHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler {
                                                            onTapped: win.openImagePreview(imageFieldBox.imgUrl, imageFieldBox.imgName, imageFieldBox.imgW, imageFieldBox.imgH, fieldDelegate.modelData.name)
                                                        }
                                                    }

                                                    Rectangle {
                                                        visible: imageFieldBox.imgUrl !== ""
                                                        implicitHeight: 28
                                                        implicitWidth: clrImgLbl.implicitWidth + 16
                                                        Layout.preferredHeight: 28
                                                        Layout.preferredWidth: clrImgLbl.implicitWidth + 16
                                                        radius: Math.min(4, theme.radius)
                                                        color: clrImgHover.hovered ? win.dangerBgHover : win.surfaceCard
                                                        border.width: 1
                                                        border.color: clrImgHover.hovered ? win.dangerBorder : win.borderDefault

                                                        Label {
                                                            id: clrImgLbl
                                                            anchors.centerIn: parent
                                                            text: qsTr("Clear")
                                                            color: clrImgHover.hovered ? win.dangerText : win.textMuted
                                                            font.pixelSize: 12
                                                        }
                                                        HoverHandler { id: clrImgHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler { onTapped: win.setRecordFieldValue(fieldDelegate.fieldId, "") }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    // File Attachment Picker & Actions
                                    Rectangle {
                                        id: fileFieldBox
                                        objectName: "recordFileField_" + fieldDelegate.index
                                        visible: fieldDelegate.modelData.datatype === "File"
                                        Layout.fillWidth: true
                                        implicitHeight: 84
                                        Layout.preferredHeight: 84
                                        radius: Math.min(4, theme.radius)
                                        color: fileFieldDropArea.containsDrag ? win.dropHighlight : win.surfaceInput
                                        border.width: fileFieldDropArea.containsDrag ? 2 : 1
                                        border.color: fileFieldDropArea.containsDrag ? theme.accent : win.borderDefault

                                        readonly property var info: visible && fieldDelegate.currentValue !== ""
                                            ? backend.blobInfo(fieldDelegate.currentValue)
                                            : ({})
                                        readonly property bool hasFile: Boolean(info.id && info.id > 0)
                                        readonly property string fileName: info.filename ? String(info.filename) : ""
                                        readonly property string fileExt: info.extension ? String(info.extension) : "FILE"
                                        readonly property string fileSizeLabel: info.sizeLabel ? String(info.sizeLabel) : ""

                                        DropArea {
                                            id: fileFieldDropArea
                                            anchors.fill: parent
                                            enabled: fileFieldBox.visible
                                            onEntered: (drag) => {
                                                drag.accepted = drag.hasUrls && drag.urls.length > 0
                                            }
                                            onDropped: (drop) => {
                                                if (drop.hasUrls && drop.urls.length > 0) {
                                                    let ref = backend.importAttachmentUrl(drop.urls[0])
                                                    if (ref !== "") {
                                                        win.setRecordFieldValue(fieldDelegate.fieldId, ref)
                                                        drop.accept(Qt.CopyAction)
                                                    }
                                                }
                                            }
                                        }

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 10
                                            spacing: 12

                                            // 56x56 Extension Badge Box (click to open or pick)
                                            Rectangle {
                                                Layout.preferredWidth: 56
                                                Layout.preferredHeight: 56
                                                implicitWidth: 56
                                                implicitHeight: 56
                                                radius: Math.min(4, theme.radius)
                                                color: fileFieldBox.hasFile ? win.fileBadgeColor(fileFieldBox.fileExt) : win.surfaceInput
                                                border.width: 1
                                                border.color: formFileBadgeHover.hovered ? theme.accent : win.borderDefault

                                                Label {
                                                    anchors.centerIn: parent
                                                    text: fileFieldBox.hasFile ? fileFieldBox.fileExt : qsTr("None")
                                                    color: fileFieldBox.hasFile ? "white" : win.textSubtle
                                                    font.pixelSize: fileFieldBox.hasFile ? 12 : 11
                                                    font.weight: fileFieldBox.hasFile ? Font.Bold : Font.Normal
                                                    font.family: fileFieldBox.hasFile ? "monospace" : ""
                                                }

                                                HoverHandler {
                                                    id: formFileBadgeHover
                                                    cursorShape: Qt.PointingHandCursor
                                                }
                                                TapHandler {
                                                    onTapped: {
                                                        if (fileFieldBox.hasFile)
                                                            backend.openBlobAttachment(fieldDelegate.currentValue)
                                                        else
                                                            backend.pickFileDialog(fieldDelegate.fieldId)
                                                    }
                                                }
                                            }

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 6

                                                Label {
                                                    Layout.fillWidth: true
                                                    elide: Text.ElideMiddle
                                                    text: fileFieldBox.hasFile
                                                        ? (fileFieldBox.fileName !== "" ? fileFieldBox.fileName : qsTr("Attached file"))
                                                          + (fileFieldBox.fileSizeLabel !== "" ? (" · " + fileFieldBox.fileSizeLabel) : "")
                                                        : qsTr("Drop any file here or choose a file")
                                                    color: fileFieldBox.hasFile ? win.textSecondary : win.textMuted
                                                    font.pixelSize: 12
                                                }

                                                RowLayout {
                                                    spacing: 8

                                                    Rectangle {
                                                        objectName: "recordFilePickBtn_" + fieldDelegate.index
                                                        implicitHeight: 28
                                                        implicitWidth: pickFileLbl.implicitWidth + 18
                                                        Layout.preferredHeight: 28
                                                        Layout.preferredWidth: pickFileLbl.implicitWidth + 18
                                                        radius: Math.min(4, theme.radius)
                                                        color: pickFileHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                                                        border.width: 1
                                                        border.color: pickFileHover.hovered ? theme.accent : win.borderStrong

                                                        Label {
                                                            id: pickFileLbl
                                                            anchors.centerIn: parent
                                                            text: fileFieldBox.hasFile ? qsTr("Replace…") : qsTr("Choose file…")
                                                            color: win.textPrimary
                                                            font.pixelSize: 12
                                                        }
                                                        HoverHandler { id: pickFileHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler { onTapped: backend.pickFileDialog(fieldDelegate.fieldId) }
                                                    }

                                                    Rectangle {
                                                        visible: fileFieldBox.hasFile
                                                        implicitHeight: 28
                                                        implicitWidth: openFileLbl.implicitWidth + 18
                                                        Layout.preferredHeight: 28
                                                        Layout.preferredWidth: openFileLbl.implicitWidth + 18
                                                        radius: Math.min(4, theme.radius)
                                                        color: openFileHover.hovered ? win.surfaceButtonHover : win.surfaceCard
                                                        border.width: 1
                                                        border.color: win.borderDefault

                                                        Label {
                                                            id: openFileLbl
                                                            anchors.centerIn: parent
                                                            text: qsTr("Open")
                                                            color: win.textSecondary
                                                            font.pixelSize: 12
                                                        }
                                                        HoverHandler { id: openFileHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler { onTapped: backend.openBlobAttachment(fieldDelegate.currentValue) }
                                                    }

                                                    Rectangle {
                                                        visible: fileFieldBox.hasFile
                                                        implicitHeight: 28
                                                        implicitWidth: saveFileLbl.implicitWidth + 18
                                                        Layout.preferredHeight: 28
                                                        Layout.preferredWidth: saveFileLbl.implicitWidth + 18
                                                        radius: Math.min(4, theme.radius)
                                                        color: saveFileHover.hovered ? win.surfaceButtonHover : win.surfaceCard
                                                        border.width: 1
                                                        border.color: win.borderDefault

                                                        Label {
                                                            id: saveFileLbl
                                                            anchors.centerIn: parent
                                                            text: qsTr("Save as…")
                                                            color: win.textSecondary
                                                            font.pixelSize: 12
                                                        }
                                                        HoverHandler { id: saveFileHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler { onTapped: backend.saveBlobDialog(fieldDelegate.currentValue) }
                                                    }

                                                    Rectangle {
                                                        visible: fileFieldBox.hasFile
                                                        implicitHeight: 28
                                                        implicitWidth: clrFileLbl.implicitWidth + 16
                                                        Layout.preferredHeight: 28
                                                        Layout.preferredWidth: clrFileLbl.implicitWidth + 16
                                                        radius: Math.min(4, theme.radius)
                                                        color: clrFileHover.hovered ? win.dangerBgHover : win.surfaceCard
                                                        border.width: 1
                                                        border.color: clrFileHover.hovered ? win.dangerBorder : win.borderDefault

                                                        Label {
                                                            id: clrFileLbl
                                                            anchors.centerIn: parent
                                                            text: qsTr("Clear")
                                                            color: clrFileHover.hovered ? win.dangerText : win.textMuted
                                                            font.pixelSize: 12
                                                        }
                                                        HoverHandler { id: clrFileHover; cursorShape: Qt.PointingHandCursor }
                                                        TapHandler { onTapped: win.setRecordFieldValue(fieldDelegate.fieldId, "") }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    // Standard Text / Number / Euros / Date / Tags / URL / Email Input
                                    Rectangle {
                                        id: textInputBox
                                        visible: fieldDelegate.modelData.datatype !== "YesNo" && fieldDelegate.modelData.datatype !== "List"
                                            && fieldDelegate.modelData.datatype !== "Status" && fieldDelegate.modelData.datatype !== "Relation"
                                            && fieldDelegate.modelData.datatype !== "Stars" && fieldDelegate.modelData.datatype !== "Formula"
                                            && fieldDelegate.modelData.datatype !== "Image" && fieldDelegate.modelData.datatype !== "File"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 36
                                        radius: Math.min(4, theme.radius)
                                        color: win.surfaceInput
                                        border.width: valTextInput.activeFocus ? 2 : 1
                                        border.color: valTextInput.activeFocus ? theme.accent : win.borderDefault

                                        TextInput {
                                            id: valTextInput
                                            objectName: "recordFieldInput_" + fieldDelegate.index
                                            anchors.fill: parent
                                            anchors.leftMargin: 10
                                            anchors.rightMargin: 10
                                            verticalAlignment: TextInput.AlignVCenter
                                            color: win.textPrimary
                                            font.pixelSize: 13
                                            selectByMouse: true
                                            Component.onCompleted: text = fieldDelegate.currentValue
                                            onTextChanged: {
                                                if (text !== fieldDelegate.currentValue)
                                                    win.setRecordFieldValue(fieldDelegate.fieldId, text)
                                            }
                                            Keys.onReturnPressed: win.submitRecordDialog(false)
                                            Keys.onEnterPressed: win.submitRecordDialog(false)

                                            Connections {
                                                target: win
                                                function onRecordFormReset() {
                                                    valTextInput.text = fieldDelegate.currentValue
                                                }
                                            }

                                            Label {
                                                anchors.fill: parent
                                                verticalAlignment: Text.AlignVCenter
                                                visible: valTextInput.text === "" && !valTextInput.activeFocus
                                                text: fieldDelegate.modelData.datatype === "Date" ? "YYYY-MM-DD" : fieldDelegate.modelData.name
                                                color: win.textSubtle
                                                font.pixelSize: 12
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Item { Layout.fillWidth: true }
                        DialogButton {
                            text: qsTr("Cancel")
                            onClicked: win.closeRecordDialog()
                        }
                        DialogButton {
                            visible: win.editingRecordIndex <= 0
                            text: qsTr("Save & add another")
                            onClicked: win.submitRecordDialog(true)
                        }
                        DialogButton {
                            text: qsTr("Save")
                            primary: true
                            onClicked: win.submitRecordDialog(false)
                        }
                    }
                }
            }
        }

        // --- Confirmations ---
        ConfirmDialog {
            visible: win.deleteTableConfirmVisible
            title: qsTr("Delete table \"%1\"?").arg(backend.currentTableName)
            message: qsTr("All attributes and records in this table will be removed. You can undo with Ctrl+Z.")
            buttons: [
                { text: qsTr("Delete"), mnemonic: "D", primary: true },
                { text: qsTr("Cancel"), mnemonic: "C" }
            ]
            onChosen: (index) => {
                win.deleteTableConfirmVisible = false
                if (index === 0)
                    backend.deleteTable(backend.currentTableId)
            }
            onDismissed: win.deleteTableConfirmVisible = false
        }

        ConfirmDialog {
            visible: win.deleteRecordConfirmVisible
            title: qsTr("Delete record #%1?").arg(backend.selectedRecordIndex)
            message: qsTr("This record will be removed from \"%1\". You can undo with Ctrl+Z.").arg(backend.currentTableName)
            buttons: [
                { text: qsTr("Delete"), mnemonic: "D", primary: true },
                { text: qsTr("Cancel"), mnemonic: "C" }
            ]
            onChosen: (index) => {
                win.deleteRecordConfirmVisible = false
                if (index === 0)
                    backend.deleteRecord(backend.selectedRecordIndex)
            }
            onDismissed: win.deleteRecordConfirmVisible = false
        }

        ConfirmDialog {
            visible: win.discardRecordConfirmVisible
            title: qsTr("Discard unsaved record changes?")
            message: qsTr("Your changes in the current form have not been saved.")
            buttons: [
                { text: qsTr("Discard"), mnemonic: "D", primary: true },
                { text: qsTr("Keep editing"), mnemonic: "K" }
            ]
            onChosen: (index) => {
                win.discardRecordConfirmVisible = false
                if (index === 0) {
                    win.recordDirty = false
                    win.recordDialogVisible = false
                }
            }
            onDismissed: win.discardRecordConfirmVisible = false
        }

        ConfirmDialog {
            visible: win.quitConfirmVisible
            title: qsTr("Quit with unsaved form changes?")
            message: qsTr("You have unsaved input in the open record form.")
            buttons: [
                { text: qsTr("Quit"), mnemonic: "Q", primary: true },
                { text: qsTr("Cancel"), mnemonic: "C" }
            ]
            onChosen: (index) => {
                win.quitConfirmVisible = false
                if (index === 0)
                    Qt.quit()
            }
            onDismissed: win.quitConfirmVisible = false
        }

        // --- Click-to-Zoom Image Preview Lightbox ---
        Rectangle {
            id: imagePreviewOverlay
            objectName: "imagePreviewOverlay"
            visible: win.imagePreviewVisible
            anchors.fill: parent
            color: win.scrimColor
            z: 100

            // Absorb all pointer events on the backdrop so clicks never pass through to underlying controls.
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                onPressed: (mouse) => { mouse.accepted = true }
                onClicked: (mouse) => {
                    mouse.accepted = true
                    Qt.callLater(win.closeImagePreview)
                }
            }

            DialogPanel {
                id: imagePreviewPanel
                objectName: "imagePreviewPanel"
                anchors.centerIn: parent
                width: Math.min(760, parent.width - 140)
                height: Math.min(540, parent.height - 120)

                // Block clicks inside the panel from reaching the backdrop MouseArea.
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onPressed: (mouse) => { mouse.accepted = true }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    // Top Bar (Title, Dimensions, Zoom Controls, Close)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            Layout.fillWidth: true
                            text: win.imagePreviewTitle
                            color: win.textPrimary
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Label {
                            visible: win.imagePreviewMeta !== ""
                            text: win.imagePreviewMeta
                            color: win.textMuted
                            font.pixelSize: 12
                            font.family: "monospace"
                        }

                        Rectangle {
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 18
                            color: win.borderDefault
                        }

                        // Zoom Out (-)
                        Rectangle {
                            implicitWidth: 28; implicitHeight: 28
                            radius: Math.min(4, theme.radius)
                            color: zoomOutMouse.containsMouse ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault
                            opacity: win.imagePreviewZoom > 1.0 ? 1.0 : 0.45

                            Label {
                                anchors.centerIn: parent
                                text: "−"
                                color: win.textPrimary
                                font.pixelSize: 14
                            }
                            MouseArea {
                                id: zoomOutMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: (mouse) => {
                                    mouse.accepted = true
                                    win.adjustImagePreviewZoom(-0.5)
                                }
                            }
                        }

                        // Zoom % / Reset to Fit
                        Rectangle {
                            implicitWidth: zoomPctLbl.implicitWidth + 16
                            implicitHeight: 28
                            Layout.preferredWidth: zoomPctLbl.implicitWidth + 16
                            Layout.preferredHeight: 28
                            radius: Math.min(4, theme.radius)
                            color: zoomResetMouse.containsMouse ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault

                            Label {
                                id: zoomPctLbl
                                anchors.centerIn: parent
                                text: Math.round(win.imagePreviewZoom * 100) + "%"
                                color: win.textSecondary
                                font.pixelSize: 12
                                font.family: "monospace"
                            }
                            MouseArea {
                                id: zoomResetMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: (mouse) => {
                                    mouse.accepted = true
                                    win.imagePreviewZoom = 1.0
                                }
                            }
                        }

                        // Zoom In (+)
                        Rectangle {
                            implicitWidth: 28; implicitHeight: 28
                            radius: Math.min(4, theme.radius)
                            color: zoomInMouse.containsMouse ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault
                            opacity: win.imagePreviewZoom < 4.0 ? 1.0 : 0.45

                            Label {
                                anchors.centerIn: parent
                                text: "+"
                                color: win.textPrimary
                                font.pixelSize: 14
                            }
                            MouseArea {
                                id: zoomInMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: (mouse) => {
                                    mouse.accepted = true
                                    win.adjustImagePreviewZoom(0.5)
                                }
                            }
                        }

                        // Close Button
                        Rectangle {
                            objectName: "imagePreviewCloseBtn"
                            implicitWidth: 28; implicitHeight: 28
                            radius: Math.min(4, theme.radius)
                            color: closePrevMouse.containsMouse ? win.dangerBgHover : win.surfaceButton
                            border.width: 1
                            border.color: closePrevMouse.containsMouse ? win.dangerBorder : win.borderDefault

                            Label {
                                anchors.centerIn: parent
                                text: "×"
                                color: closePrevMouse.containsMouse ? win.dangerText : win.textSecondary
                                font.pixelSize: 16
                            }
                            MouseArea {
                                id: closePrevMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: (mouse) => {
                                    mouse.accepted = true
                                    Qt.callLater(win.closeImagePreview)
                                }
                            }
                        }
                    }

                    // Image Viewport (Click to toggle zoom, Wheel to zoom, Drag to pan)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceInput
                        border.width: 1
                        border.color: win.borderSubtle
                        clip: true

                        Flickable {
                            id: previewFlick
                            anchors.fill: parent
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            interactive: win.imagePreviewZoom > 1.01

                            readonly property real maxFitW: Math.max(120, width - 20)
                            readonly property real maxFitH: Math.max(120, height - 20)
                            readonly property real natW: previewImg.implicitWidth > 0 ? previewImg.implicitWidth : maxFitW
                            readonly property real natH: previewImg.implicitHeight > 0 ? previewImg.implicitHeight : maxFitH
                            readonly property real fitScale: Math.min(1.0, maxFitW / natW, maxFitH / natH)
                            readonly property real fitW: natW * fitScale
                            readonly property real fitH: natH * fitScale

                            contentWidth: Math.max(width, fitW * win.imagePreviewZoom)
                            contentHeight: Math.max(height, fitH * win.imagePreviewZoom)

                            WheelHandler {
                                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                                onWheel: (event) => {
                                    if (event.angleDelta.y > 0)
                                        win.adjustImagePreviewZoom(0.25)
                                    else if (event.angleDelta.y < 0)
                                        win.adjustImagePreviewZoom(-0.25)
                                    event.accepted = true
                                }
                            }

                            Item {
                                width: previewFlick.contentWidth
                                height: previewFlick.contentHeight

                                Image {
                                    id: previewImg
                                    objectName: "imagePreviewImage"
                                    anchors.centerIn: parent
                                    width: previewFlick.fitW * win.imagePreviewZoom
                                    height: previewFlick.fitH * win.imagePreviewZoom
                                    source: win.imagePreviewUrl
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                    mipmap: true
                                    asynchronous: false

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: win.imagePreviewZoom > 1.01 ? Qt.OpenHandCursor : Qt.PointingHandCursor
                                        onClicked: (mouse) => {
                                            mouse.accepted = true
                                            win.imagePreviewZoom = win.imagePreviewZoom > 1.01 ? 1.0 : 2.0
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Click image to zoom · Scroll to adjust · Esc to close")
                        color: win.textMuted
                        font.pixelSize: 11
                    }
                }
            }
        }

        // --- Sample Table Chooser Modal ---
        Rectangle {
            visible: win.sampleDialogVisible
            anchors.fill: parent
            color: win.scrimColor

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                onPressed: (mouse) => { mouse.accepted = true }
                onClicked: win.sampleDialogVisible = false
            }

            DialogPanel {
                id: sampleDialogPanel
                objectName: "sampleDialogPanel"
                anchors.centerIn: parent
                width: Math.min(720, parent.width - 80)
                height: Math.min(sampleHeaderRow.implicitHeight + sampleGrid.implicitHeight + 54, parent.height - 64)

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onPressed: (mouse) => { mouse.accepted = true }
                }

                ColumnLayout {
                    id: sampleDialogCol
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 14

                    RowLayout {
                        id: sampleHeaderRow
                        Layout.fillWidth: true
                        spacing: 12

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Choose a sample table")
                                color: win.textPrimary
                                font.pixelSize: 17
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Pick a ready-made collection with typed fields, filters, formulas, and totals.")
                                color: win.textMuted
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                        }

                        DialogButton {
                            objectName: "sampleDialogCloseBtn"
                            Layout.alignment: Qt.AlignRight | Qt.AlignTop
                            text: qsTr("Close")
                            onClicked: win.sampleDialogVisible = false
                        }
                    }

                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: sampleGrid.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        ScrollBar.vertical: ScrollBar {
                            policy: ScrollBar.AsNeeded
                        }

                        GridLayout {
                            id: sampleGrid
                            width: parent.width
                            columns: 2
                            columnSpacing: 10
                            rowSpacing: 10

                            Repeater {
                                model: [
                                    {
                                        key: "inventory",
                                        title: qsTr("Inventory"),
                                        meta: qsTr("25 items · Tech gear, photos & formulas"),
                                        preview: "qrc:/samples/thinkpad-x1.jpg",
                                        accent: "#facc15",
                                        bg: ""
                                    },
                                    {
                                        key: "flowers",
                                        title: qsTr("Flowers"),
                                        meta: qsTr("12 items · Florist catalog, seasons & fragrance"),
                                        preview: "qrc:/samples/flower-rose.jpg",
                                        accent: "#f43f5e",
                                        bg: ""
                                    },
                                    {
                                        key: "vinyl_records",
                                        title: qsTr("Vinyl Records"),
                                        meta: qsTr("12 items · Albums, genres, condition & value"),
                                        preview: "qrc:/samples/vinyl-rock.jpg",
                                        accent: "#f59e0b",
                                        bg: ""
                                    },
                                    {
                                        key: "sportswear",
                                        title: qsTr("Sportswear"),
                                        meta: qsTr("12 items · Athletic gear, stock & totals"),
                                        preview: "qrc:/samples/sport-shoes.jpg",
                                        accent: "#22c55e",
                                        bg: ""
                                    },
                                    {
                                        key: "projects",
                                        title: qsTr("Projects"),
                                        meta: qsTr("10 items · Deadlines, budgets & remaining"),
                                        preview: "",
                                        accent: "#60a5fa",
                                        bg: ""
                                    },
                                    {
                                        key: "tasks",
                                        title: qsTr("Tasks"),
                                        meta: qsTr("12 items · Priorities, due dates, tags & done"),
                                        preview: "",
                                        accent: "#4ade80",
                                        bg: ""
                                    },
                                    {
                                        key: "customers",
                                        title: qsTr("Customers"),
                                        meta: qsTr("12 items · Contacts, emails, URLs & revenue"),
                                        preview: "",
                                        accent: "#c084fc",
                                        bg: ""
                                    },
                                    {
                                        key: "bank_balance",
                                        title: qsTr("Bank Balance"),
                                        meta: qsTr("15 items · Income, expenses & net balance"),
                                        preview: "",
                                        accent: "#facc15",
                                        bg: ""
                                    }
                                ]

                                Rectangle {
                                    required property var modelData
                                    objectName: "samplePresetCard_" + modelData.key
                                    Layout.fillWidth: true
                                    implicitHeight: 78
                                    height: 78
                                    radius: Math.min(6, theme.radius)
                                    color: presetMouse.containsMouse ? win.surfaceHover : win.surfaceCard
                                    border.width: 1
                                    border.color: presetMouse.containsMouse ? theme.accent : win.surfaceButtonHover

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 12

                                        Rectangle {
                                            Layout.preferredWidth: 58
                                            Layout.preferredHeight: 58
                                            implicitWidth: 58
                                            implicitHeight: 58
                                            radius: Math.min(4, theme.radius)
                                            color: modelData.preview !== "" ? win.surfaceInput : win.mixColor(win.surfaceCard, modelData.accent, theme.light ? 0.14 : 0.18)
                                            border.width: 1
                                            border.color: modelData.preview !== "" ? win.borderDefault : Qt.rgba(Qt.color(modelData.accent).r, Qt.color(modelData.accent).g, Qt.color(modelData.accent).b, 0.35)
                                            clip: true

                                            Image {
                                                visible: modelData.preview !== ""
                                                anchors.fill: parent
                                                anchors.margins: 1
                                                source: modelData.preview
                                                sourceSize.width: 116
                                                sourceSize.height: 116
                                                fillMode: Image.PreserveAspectCrop
                                                smooth: true
                                                mipmap: true
                                            }

                                            // Geometric icon for Projects (Gantt bars)
                                            Column {
                                                visible: modelData.key === "projects"
                                                anchors.centerIn: parent
                                                spacing: 6
                                                Rectangle { width: 32; height: 5; radius: 2.5; color: modelData.accent }
                                                Rectangle { x: 8; width: 26; height: 5; radius: 2.5; color: modelData.accent; opacity: 0.78 }
                                                Rectangle { x: 4; width: 22; height: 5; radius: 2.5; color: modelData.accent; opacity: 0.55 }
                                            }

                                            // Geometric icon for Tasks (checklist rows)
                                            Column {
                                                visible: modelData.key === "tasks"
                                                anchors.centerIn: parent
                                                spacing: 6
                                                Repeater {
                                                    model: 3
                                                    Row {
                                                        required property int index
                                                        spacing: 5
                                                        Rectangle {
                                                            width: 7; height: 7; radius: 2
                                                            color: index < 2 ? modelData.accent : "transparent"
                                                            border.width: 1.5; border.color: modelData.accent
                                                        }
                                                        Rectangle {
                                                            anchors.verticalCenter: parent.verticalCenter
                                                            width: index === 1 ? 18 : 22; height: 3; radius: 1.5
                                                            color: modelData.accent; opacity: index < 2 ? 0.85 : 0.45
                                                        }
                                                    }
                                                }
                                            }

                                            // Geometric icon for Customers (user profile silhouette)
                                            Item {
                                                visible: modelData.key === "customers"
                                                anchors.centerIn: parent
                                                width: 34; height: 34
                                                Rectangle {
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    y: 3; width: 12; height: 12; radius: 6
                                                    color: modelData.accent
                                                }
                                                Rectangle {
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    y: 18; width: 24; height: 13; radius: 6
                                                    color: modelData.accent; opacity: 0.82
                                                }
                                            }

                                            // Geometric icon for Bank Balance (ledger chart + €)
                                            Row {
                                                visible: modelData.key === "bank_balance"
                                                anchors.centerIn: parent
                                                spacing: 4
                                                Rectangle { anchors.bottom: parent.bottom; width: 5; height: 12; radius: 1.5; color: modelData.accent; opacity: 0.5 }
                                                Rectangle { anchors.bottom: parent.bottom; width: 5; height: 19; radius: 1.5; color: modelData.accent; opacity: 0.72 }
                                                Rectangle { anchors.bottom: parent.bottom; width: 5; height: 15; radius: 1.5; color: modelData.accent; opacity: 0.62 }
                                                Rectangle { anchors.bottom: parent.bottom; width: 5; height: 26; radius: 1.5; color: modelData.accent }
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3

                                            Label {
                                                Layout.fillWidth: true
                                                text: modelData.title
                                                color: presetMouse.containsMouse ? theme.accent : win.textPrimary
                                                font.pixelSize: 14
                                                font.weight: Font.DemiBold
                                                elide: Text.ElideRight
                                            }

                                            Label {
                                                Layout.fillWidth: true
                                                text: modelData.meta
                                                color: win.textMuted
                                                font.pixelSize: 11
                                                wrapMode: Text.WordWrap
                                                maximumLineCount: 2
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }

                                    MouseArea {
                                        id: presetMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: (mouse) => {
                                            mouse.accepted = true
                                            win.sampleDialogVisible = false
                                            backend.createSampleTableAsync(modelData.key)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // --- Busy / Progress Indicator Overlay ---
        Rectangle {
            id: busyOverlay
            objectName: "busyOverlay"
            visible: backend.busy
            anchors.fill: parent
            color: win.scrimLight
            z: 150

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                onPressed: (mouse) => { mouse.accepted = true }
            }

            DialogPanel {
                anchors.centerIn: parent
                width: Math.max(280, busyCol.implicitWidth + 48)
                height: busyCol.implicitHeight + 36

                ColumnLayout {
                    id: busyCol
                    anchors.centerIn: parent
                    width: parent.width - 40
                    spacing: 12

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 10

                        BusyIndicator {
                            running: backend.busy
                            implicitWidth: 22
                            implicitHeight: 22
                            Material.accent: theme.accent
                        }

                        Label {
                            text: backend.busyMessage !== "" ? backend.busyMessage : qsTr("Working…")
                            color: win.textPrimary
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                    }

                    ProgressBar {
                        Layout.fillWidth: true
                        indeterminate: backend.busyProgress < 0
                        value: backend.busyProgress >= 0 ? backend.busyProgress : 0
                        Material.accent: theme.accent
                    }
                }
            }
        }

        // --- Keyboard Shortcuts Overlay (?) ---
        Rectangle {
            visible: win.helpVisible
            anchors.fill: parent
            color: win.scrimColor

            MouseArea {
                anchors.fill: parent
                onClicked: win.helpVisible = false
            }

            DialogPanel {
                anchors.centerIn: parent
                width: helpCol.width + 56
                height: helpCol.height + 48

                Column {
                    id: helpCol
                    anchors.centerIn: parent
                    spacing: 8

                    Label {
                        text: qsTr("Keyboard shortcuts")
                        color: win.textPrimary
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        bottomPadding: 8
                    }

                    Repeater {
                        model: [
                            { keys: "Space", action: qsTr("Add a new record (or table)") },
                            { keys: "Enter", action: qsTr("Edit the selected record") },
                            { keys: "Up / Down", action: qsTr("Select previous / next record") },
                            { keys: "S", action: qsTr("Check / uncheck current record") },
                            { keys: "Ctrl+A", action: qsTr("Check / uncheck all visible records") },
                            { keys: "X / Delete", action: qsTr("Delete the selected record") },
                            { keys: "N", action: qsTr("Create a new table") },
                            { keys: "R", action: qsTr("Rename or edit current table") },
                            { keys: "F", action: qsTr("Manage table attributes") },
                            { keys: "1–9", action: qsTr("Switch to table 1–9") },
                            { keys: "/", action: qsTr("Focus search box") },
                            { keys: "A", action: qsTr("Ask AI (Text-to-SQL query)") },
                            { keys: "I", action: qsTr("Import CSV into a table") },
                            { keys: "E", action: qsTr("Export current table to CSV") },
                            { keys: "Ctrl+P", action: qsTr("Print or save records as PDF") },
                            { keys: "O", action: qsTr("Open a SQLite database file") },
                            { keys: "P", action: qsTr("Password & auto-lock settings") },
                            { keys: "L", action: qsTr("Lock database") },
                            { keys: "Ctrl+Z", action: qsTr("Undo (Ctrl+Shift+Z redo)") },
                            { keys: "?", action: qsTr("Show keyboard shortcuts") },
                            { keys: "Q", action: qsTr("Quit") }
                        ]

                        Row {
                            required property var modelData
                            spacing: 18

                            Label {
                                width: 110
                                text: modelData.keys
                                color: theme.accent
                                font.pixelSize: 13
                                font.family: "monospace"
                                font.weight: Font.DemiBold
                            }
                            Label {
                                text: modelData.action
                                color: win.textSecondary
                                font.pixelSize: 13
                            }
                        }
                    }
                }
            }
        }

        // --- Print Records Dialog (Live WYSIWYG Preview + Print / Save PDF) ---
        Rectangle {
            id: printDialogOverlay
            objectName: "printDialogOverlay"
            visible: win.printDialogVisible
            anchors.fill: parent
            color: win.scrimColor
            z: 155

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                onClicked: win.closePrintDialog()
            }

            DialogPanel {
                id: printDialogPanel
                objectName: "printDialogPanel"
                anchors.centerIn: parent
                width: Math.min(960, parent.width - 48)
                height: Math.min(640, parent.height - 48)

                MouseArea {
                    anchors.fill: parent
                    onClicked: (mouse) => { mouse.accepted = true }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 14

                    // Header row
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Print records")
                                color: win.textPrimary
                                font.pixelSize: 18
                                font.weight: Font.DemiBold
                                horizontalAlignment: Text.AlignLeft
                            }

                            Label {
                                text: backend.currentTableName
                                color: win.textMuted
                                font.pixelSize: 12
                                horizontalAlignment: Text.AlignLeft
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Rectangle {
                            objectName: "printDialogCloseBtn"
                            Layout.preferredWidth: 30
                            Layout.preferredHeight: 30
                            radius: Math.min(4, theme.radius)
                            color: printCloseHover.hovered ? win.surfaceButtonHover : win.surfaceButton
                            border.width: 1
                            border.color: win.borderDefault

                            Label {
                                anchors.centerIn: parent
                                text: "×"
                                color: win.textSecondary
                                font.pixelSize: 16
                            }
                            HoverHandler { id: printCloseHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.closePrintDialog() }
                        }
                    }

                    // Body: Left options pane + Right live paper preview
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 18

                        // Left Controls Pane
                        Flickable {
                            Layout.preferredWidth: 274
                            Layout.fillHeight: true
                            contentWidth: width
                            contentHeight: printControlsCol.implicitHeight
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds

                            ColumnLayout {
                                id: printControlsCol
                                width: parent.width
                                spacing: 14

                                // Scope selector
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        text: qsTr("Records to print")
                                        color: win.textMuted
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }

                                    Repeater {
                                        model: [
                                            {
                                                code: "selected",
                                                label: qsTr("Selected records"),
                                                count: backend.checkedRecordCount,
                                                enabled: backend.checkedRecordCount > 0
                                            },
                                            {
                                                code: "filtered",
                                                label: backend.hasActiveFilters ? qsTr("Filtered records") : qsTr("All table records"),
                                                count: backend.recordCount,
                                                enabled: backend.recordCount > 0
                                            },
                                            {
                                                code: "focused",
                                                label: backend.selectedRecordIndex > 0
                                                    ? qsTr("Current record (#%1)").arg(backend.selectedRecordIndex)
                                                    : qsTr("Current record"),
                                                count: backend.selectedRecordIndex > 0 ? 1 : 0,
                                                enabled: backend.selectedRecordIndex > 0
                                            }
                                        ]

                                        Rectangle {
                                            required property var modelData
                                            objectName: "printScope_" + modelData.code
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 34
                                            radius: Math.min(4, theme.radius)
                                            readonly property bool active: win.printScope === modelData.code
                                            opacity: modelData.enabled ? 1.0 : 0.45
                                            color: active ? win.surfaceSelected : (scopeHover.hovered && modelData.enabled ? win.surfaceHover : win.surfaceCard)
                                            border.width: 1
                                            border.color: active ? theme.accent : win.borderDefault

                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 10
                                                anchors.rightMargin: 10
                                                spacing: 8

                                                Rectangle {
                                                    Layout.preferredWidth: 14
                                                    Layout.preferredHeight: 14
                                                    radius: 7
                                                    color: "transparent"
                                                    border.width: parent.parent.active ? 4 : 1.5
                                                    border.color: parent.parent.active ? theme.accent : win.borderStrong
                                                }

                                                Label {
                                                    Layout.fillWidth: true
                                                    text: modelData.label
                                                    color: parent.parent.active ? win.textPrimary : win.textSecondary
                                                    font.pixelSize: 12
                                                    font.weight: parent.parent.active ? Font.DemiBold : Font.Normal
                                                    elide: Text.ElideRight
                                                }

                                                Label {
                                                    text: {
                                                        var _ = translator.language
                                                        return Number(modelData.count).toLocaleString(Qt.locale(), 'f', 0)
                                                    }
                                                    color: parent.parent.active ? theme.accent : win.textMuted
                                                    font.pixelSize: 11
                                                    font.weight: Font.DemiBold
                                                }
                                            }
                                            HoverHandler { id: scopeHover; cursorShape: modelData.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                            TapHandler {
                                                enabled: modelData.enabled
                                                onTapped: {
                                                    win.printScope = modelData.code
                                                    printPreviewItem.currentPage = 0
                                                }
                                            }
                                        }
                                    }
                                }

                                // Layout selector
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        text: qsTr("Presentation")
                                        color: win.textMuted
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Repeater {
                                            model: [
                                                { code: "table", label: qsTr("Table list") },
                                                { code: "cards", label: qsTr("Record cards") }
                                            ]

                                            Rectangle {
                                                required property var modelData
                                                objectName: "printLayout_" + modelData.code
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: 32
                                                radius: Math.min(4, theme.radius)
                                                readonly property bool active: win.printLayoutMode === modelData.code
                                                color: active ? theme.accent : win.surfaceButton
                                                border.width: 1
                                                border.color: active ? theme.accent : win.borderDefault

                                                Label {
                                                    anchors.centerIn: parent
                                                    width: parent.width - 10
                                                    horizontalAlignment: Text.AlignHCenter
                                                    elide: Text.ElideRight
                                                    text: modelData.label
                                                    color: parent.active ? theme.accentForeground : win.textPrimary
                                                    font.pixelSize: 12
                                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler {
                                                    onTapped: {
                                                        win.printLayoutMode = modelData.code
                                                        printPreviewItem.currentPage = 0
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                // Orientation selector
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        text: qsTr("Orientation")
                                        color: win.textMuted
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Repeater {
                                            model: [
                                                { code: "auto", label: qsTr("Auto") },
                                                { code: "portrait", label: qsTr("Portrait") },
                                                { code: "landscape", label: qsTr("Landscape") }
                                            ]

                                            Rectangle {
                                                required property var modelData
                                                objectName: "printOrient_" + modelData.code
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: 30
                                                radius: Math.min(4, theme.radius)
                                                readonly property bool active: win.printOrientation === modelData.code
                                                color: active ? theme.accent : win.surfaceButton
                                                border.width: 1
                                                border.color: active ? theme.accent : win.borderDefault

                                                Label {
                                                    anchors.centerIn: parent
                                                    width: parent.width - 8
                                                    horizontalAlignment: Text.AlignHCenter
                                                    elide: Text.ElideRight
                                                    text: modelData.label
                                                    color: parent.active ? theme.accentForeground : win.textPrimary
                                                    font.pixelSize: 11
                                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler {
                                                    onTapped: {
                                                        win.printOrientation = modelData.code
                                                        printPreviewItem.currentPage = 0
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                // Paper size selector
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        text: qsTr("Paper size")
                                        color: win.textMuted
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Repeater {
                                            model: [
                                                { code: "a4", label: "A4" },
                                                { code: "letter", label: "US Letter" }
                                            ]

                                            Rectangle {
                                                required property var modelData
                                                objectName: "printPaper_" + modelData.code
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: 30
                                                radius: Math.min(4, theme.radius)
                                                readonly property bool active: win.printPaperSize === modelData.code
                                                color: active ? theme.accent : win.surfaceButton
                                                border.width: 1
                                                border.color: active ? theme.accent : win.borderDefault

                                                Label {
                                                    anchors.centerIn: parent
                                                    text: modelData.label
                                                    color: parent.active ? theme.accentForeground : win.textPrimary
                                                    font.pixelSize: 12
                                                    font.weight: parent.active ? Font.DemiBold : Font.Normal
                                                }
                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler {
                                                    onTapped: {
                                                        win.printPaperSize = modelData.code
                                                        printPreviewItem.currentPage = 0
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                // Include toggles
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Label {
                                        text: qsTr("Options")
                                        color: win.textMuted
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }

                                    // Include images
                                    RowLayout {
                                        visible: win.tableHasImageField
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Rectangle {
                                            Layout.preferredWidth: 16
                                            Layout.preferredHeight: 16
                                            radius: Math.min(3, theme.radius)
                                            color: win.printIncludeImages ? theme.accent : win.surfaceInput
                                            border.width: 1
                                            border.color: win.printIncludeImages ? theme.accent : win.borderStrong

                                            Label {
                                                visible: win.printIncludeImages
                                                anchors.centerIn: parent
                                                text: "✓"
                                                color: theme.accentForeground
                                                font.pixelSize: 10
                                                font.weight: Font.Bold
                                            }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.printIncludeImages = !win.printIncludeImages }
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: qsTr("Include images")
                                            color: win.textSecondary
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.printIncludeImages = !win.printIncludeImages }
                                        }
                                    }

                                    // Include footer totals
                                    RowLayout {
                                        visible: backend.hasFooterRow
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Rectangle {
                                            Layout.preferredWidth: 16
                                            Layout.preferredHeight: 16
                                            radius: Math.min(3, theme.radius)
                                            color: win.printIncludeFooter ? theme.accent : win.surfaceInput
                                            border.width: 1
                                            border.color: win.printIncludeFooter ? theme.accent : win.borderStrong

                                            Label {
                                                visible: win.printIncludeFooter
                                                anchors.centerIn: parent
                                                text: "✓"
                                                color: theme.accentForeground
                                                font.pixelSize: 10
                                                font.weight: Font.Bold
                                            }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.printIncludeFooter = !win.printIncludeFooter }
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: qsTr("Include totals row")
                                            color: win.textSecondary
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.printIncludeFooter = !win.printIncludeFooter }
                                        }
                                    }

                                    // Include record numbers
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Rectangle {
                                            Layout.preferredWidth: 16
                                            Layout.preferredHeight: 16
                                            radius: Math.min(3, theme.radius)
                                            color: win.printIncludeRecordNumbers ? theme.accent : win.surfaceInput
                                            border.width: 1
                                            border.color: win.printIncludeRecordNumbers ? theme.accent : win.borderStrong

                                            Label {
                                                visible: win.printIncludeRecordNumbers
                                                anchors.centerIn: parent
                                                text: "✓"
                                                color: theme.accentForeground
                                                font.pixelSize: 10
                                                font.weight: Font.Bold
                                            }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.printIncludeRecordNumbers = !win.printIncludeRecordNumbers }
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: qsTr("Include record numbers")
                                            color: win.textSecondary
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: win.printIncludeRecordNumbers = !win.printIncludeRecordNumbers }
                                        }
                                    }
                                }
                            }
                        }

                        // Right Live Preview Pane
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 10

                            Rectangle {
                                id: previewBackdrop
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: Math.min(6, theme.radius)
                                color: win.surfaceAlt
                                border.width: 1
                                border.color: win.borderSubtle
                                clip: true

                                readonly property real availW: Math.max(40, width - 28)
                                readonly property real availH: Math.max(40, height - 28)
                                readonly property real aspect: printPreviewItem.pageAspectRatio
                                readonly property real sheetW: (availW / availH > aspect) ? (availH * aspect) : availW
                                readonly property real sheetH: sheetW / aspect

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: Math.round(previewBackdrop.sheetW) + 2
                                    height: Math.round(previewBackdrop.sheetH) + 2
                                    color: "white"
                                    border.width: 1
                                    border.color: win.borderStrong

                                    PrintPreviewItem {
                                        id: printPreviewItem
                                        objectName: "printPreviewItem"
                                        anchors.fill: parent
                                        anchors.margins: 1
                                        sourceBackend: backend
                                        active: win.printDialogVisible
                                        scope: win.printScope
                                        layoutMode: win.printLayoutMode
                                        orientation: win.printOrientation
                                        paperSize: win.printPaperSize
                                        includeImages: win.printIncludeImages
                                        includeFooter: win.printIncludeFooter
                                        includeRecordNumbers: win.printIncludeRecordNumbers
                                        accentColor: theme.accent
                                        language: translator.language
                                    }
                                }
                            }

                            // Pagination & summary bar
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Label {
                                    text: {
                                        var _ = translator.language
                                        return qsTr("%n records", "", printPreviewItem.recordCount)
                                            + " · " + qsTr("%n pages", "", Math.max(1, printPreviewItem.pageCount))
                                    }
                                    color: win.textMuted
                                    font.pixelSize: 12
                                }

                                Item { Layout.fillWidth: true }

                                Rectangle {
                                    objectName: "printPrevPageBtn"
                                    Layout.preferredWidth: 28
                                    Layout.preferredHeight: 28
                                    radius: Math.min(4, theme.radius)
                                    readonly property bool canPrev: printPreviewItem.currentPage > 0
                                    opacity: canPrev ? 1.0 : 0.4
                                    color: (prevPgHover.hovered && canPrev) ? win.surfaceButtonHover : win.surfaceButton
                                    border.width: 1
                                    border.color: win.borderDefault

                                    Label {
                                        anchors.centerIn: parent
                                        text: "‹"
                                        color: win.textPrimary
                                        font.pixelSize: 15
                                    }
                                    HoverHandler { id: prevPgHover; cursorShape: parent.canPrev ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                    TapHandler {
                                        enabled: parent.canPrev
                                        onTapped: printPreviewItem.currentPage = printPreviewItem.currentPage - 1
                                    }
                                }

                                Label {
                                    text: {
                                        var _ = translator.language
                                        return qsTr("Page %1 of %2")
                                            .arg(Number(printPreviewItem.currentPage + 1).toLocaleString(Qt.locale(), 'f', 0))
                                            .arg(Number(Math.max(1, printPreviewItem.pageCount)).toLocaleString(Qt.locale(), 'f', 0))
                                    }
                                    color: win.textSecondary
                                    font.pixelSize: 12
                                }

                                Rectangle {
                                    objectName: "printNextPageBtn"
                                    Layout.preferredWidth: 28
                                    Layout.preferredHeight: 28
                                    radius: Math.min(4, theme.radius)
                                    readonly property bool canNext: printPreviewItem.currentPage + 1 < printPreviewItem.pageCount
                                    opacity: canNext ? 1.0 : 0.4
                                    color: (nextPgHover.hovered && canNext) ? win.surfaceButtonHover : win.surfaceButton
                                    border.width: 1
                                    border.color: win.borderDefault

                                    Label {
                                        anchors.centerIn: parent
                                        text: "›"
                                        color: win.textPrimary
                                        font.pixelSize: 15
                                    }
                                    HoverHandler { id: nextPgHover; cursorShape: parent.canNext ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                    TapHandler {
                                        enabled: parent.canNext
                                        onTapped: printPreviewItem.currentPage = printPreviewItem.currentPage + 1
                                    }
                                }
                            }
                        }
                    }

                    // Bottom Action Bar
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        DialogButton {
                            text: qsTr("Cancel")
                            onClicked: win.closePrintDialog()
                        }

                        Item { Layout.fillWidth: true }

                        DialogButton {
                            id: printSavePdfBtn
                            objectName: "printSavePdfBtn"
                            text: qsTr("Save PDF…")
                            enabled: printPreviewItem.recordCount > 0
                            onClicked: win.triggerSavePdf()
                        }

                        DialogButton {
                            id: printSubmitBtn
                            objectName: "printSubmitBtn"
                            primary: true
                            text: qsTr("Print…")
                            enabled: printPreviewItem.recordCount > 0
                            onClicked: win.triggerPrint()
                        }
                    }
                }
            }
        }

        // --- Password & Auto-Lock Dialog ---
        Rectangle {
            id: passwordDialogOverlay
            objectName: "passwordDialogOverlay"
            visible: win.passwordDialogVisible
            anchors.fill: parent
            color: win.scrimColor
            z: 160

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                onClicked: win.closePasswordDialog()
            }

            DialogPanel {
                id: passwordDialogPanel
                objectName: "passwordDialogPanel"
                anchors.centerIn: parent
                width: Math.min(460, parent.width - 48)
                height: Math.min(parent.height - 48, passwordDialogCol.implicitHeight + 44)

                MouseArea {
                    anchors.fill: parent
                    onClicked: (mouse) => { mouse.accepted = true }
                }

                ColumnLayout {
                    id: passwordDialogCol
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 14

                    // Header row
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            radius: Math.min(6, theme.radius)
                            color: win.mixColor(win.surfaceCard, theme.accent, theme.light ? 0.14 : 0.20)
                            border.width: 1
                            border.color: theme.accent

                            LockIcon {
                                anchors.centerIn: parent
                                locked: backend.encrypted
                                size: 15
                                color: theme.accent
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: backend.encrypted ? qsTr("Database password") : qsTr("Protect database")
                                color: win.textPrimary
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            Label {
                                Layout.fillWidth: true
                                text: backend.databaseName
                                color: win.textMuted
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 28
                            radius: Math.min(4, theme.radius)
                            color: pwdCloseHover.hovered ? win.surfaceButtonHover : "transparent"

                            Label {
                                anchors.centerIn: parent
                                text: "×"
                                color: win.textSecondary
                                font.pixelSize: 16
                            }
                            HoverHandler { id: pwdCloseHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.closePasswordDialog() }
                        }
                    }

                    // Mode tabs when already encrypted
                    RowLayout {
                        visible: backend.encrypted
                        Layout.fillWidth: true
                        spacing: 6

                        Rectangle {
                            objectName: "changePasswordTab"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 32
                            radius: Math.min(4, theme.radius)
                            readonly property bool active: win.passwordDialogTab === 0
                            color: active ? theme.accent : win.surfaceButton
                            border.width: 1
                            border.color: active ? theme.accent : win.borderDefault

                            Label {
                                anchors.centerIn: parent
                                text: qsTr("Change password")
                                color: parent.active ? theme.accentForeground : win.textPrimary
                                font.pixelSize: 12
                                font.weight: parent.active ? Font.DemiBold : Font.Normal
                                elide: Text.ElideRight
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                onTapped: {
                                    win.passwordDialogTab = 0
                                    win.passwordDialogError = ""
                                    currentPasswordInput.forceActiveFocus()
                                }
                            }
                        }

                        Rectangle {
                            objectName: "removePasswordTab"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 32
                            radius: Math.min(4, theme.radius)
                            readonly property bool active: win.passwordDialogTab === 1
                            color: active ? win.dangerBg : win.surfaceButton
                            border.width: 1
                            border.color: active ? win.dangerBorder : win.borderDefault

                            Label {
                                anchors.centerIn: parent
                                text: qsTr("Remove password")
                                color: parent.active ? win.dangerText : win.textPrimary
                                font.pixelSize: 12
                                font.weight: parent.active ? Font.DemiBold : Font.Normal
                                elide: Text.ElideRight
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                onTapped: {
                                    win.passwordDialogTab = 1
                                    win.passwordDialogError = ""
                                    currentPasswordInput.forceActiveFocus()
                                }
                            }
                        }
                    }

                    // Description
                    Label {
                        Layout.fillWidth: true
                        text: !backend.encrypted
                            ? qsTr("Encrypt this database file with a password. All tables, records, images, and attached files become unreadable without it.")
                            : (win.passwordDialogTab === 0
                                ? qsTr("Re-encrypt this database file with a new password.")
                                : qsTr("Decrypt this database file on disk so it opens without a password."))
                        color: (backend.encrypted && win.passwordDialogTab === 1) ? win.dangerText : win.textSecondary
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }

                    // Current password field (encrypted mode only)
                    Rectangle {
                        visible: backend.encrypted
                        Layout.fillWidth: true
                        Layout.preferredHeight: 38
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceInput
                        border.width: currentPasswordInput.activeFocus ? 2 : 1
                        border.color: currentPasswordInput.activeFocus ? theme.accent : win.borderDefault

                        TextInput {
                            id: currentPasswordInput
                            objectName: "currentPasswordInput"
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: TextInput.AlignVCenter
                            color: win.textPrimary
                            font.pixelSize: 13
                            echoMode: win.showPasswords ? TextInput.Normal : TextInput.Password
                            passwordCharacter: "•"
                            clip: true
                            selectByMouse: true
                            KeyNavigation.tab: win.passwordDialogTab === 0 ? newPasswordInput : passwordDialogSubmitBtn
                            onAccepted: {
                                if (win.passwordDialogTab === 0)
                                    newPasswordInput.forceActiveFocus()
                                else
                                    win.submitPasswordDialog()
                            }

                            Label {
                                visible: currentPasswordInput.text.length === 0
                                anchors.fill: parent
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("Current password")
                                color: win.textSubtle
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                        }
                    }

                    // New password field
                    Rectangle {
                        visible: !backend.encrypted || win.passwordDialogTab === 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: 38
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceInput
                        border.width: newPasswordInput.activeFocus ? 2 : 1
                        border.color: newPasswordInput.activeFocus ? theme.accent : win.borderDefault

                        TextInput {
                            id: newPasswordInput
                            objectName: "newPasswordInput"
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: TextInput.AlignVCenter
                            color: win.textPrimary
                            font.pixelSize: 13
                            echoMode: win.showPasswords ? TextInput.Normal : TextInput.Password
                            passwordCharacter: "•"
                            clip: true
                            selectByMouse: true
                            KeyNavigation.tab: confirmPasswordInput
                            onAccepted: confirmPasswordInput.forceActiveFocus()

                            Label {
                                visible: newPasswordInput.text.length === 0
                                anchors.fill: parent
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("New password")
                                color: win.textSubtle
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                        }
                    }

                    // Confirm password field
                    Rectangle {
                        visible: !backend.encrypted || win.passwordDialogTab === 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: 38
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceInput
                        border.width: confirmPasswordInput.activeFocus ? 2 : 1
                        border.color: confirmPasswordInput.activeFocus ? theme.accent : win.borderDefault

                        TextInput {
                            id: confirmPasswordInput
                            objectName: "confirmPasswordInput"
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: TextInput.AlignVCenter
                            color: win.textPrimary
                            font.pixelSize: 13
                            echoMode: win.showPasswords ? TextInput.Normal : TextInput.Password
                            passwordCharacter: "•"
                            clip: true
                            selectByMouse: true
                            onAccepted: win.submitPasswordDialog()

                            Label {
                                visible: confirmPasswordInput.text.length === 0
                                anchors.fill: parent
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("Confirm password")
                                color: win.textSubtle
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                        }
                    }

                    // Show passwords toggle
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            Layout.preferredWidth: 16
                            Layout.preferredHeight: 16
                            radius: Math.min(3, theme.radius)
                            color: win.showPasswords ? theme.accent : win.surfaceInput
                            border.width: 1
                            border.color: win.showPasswords ? theme.accent : win.borderStrong

                            Label {
                                visible: win.showPasswords
                                anchors.centerIn: parent
                                text: "✓"
                                color: theme.accentForeground
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.showPasswords = !win.showPasswords }
                        }

                        Label {
                            text: qsTr("Show passwords")
                            color: win.textSecondary
                            font.pixelSize: 12
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.showPasswords = !win.showPasswords }
                        }

                        Item { Layout.fillWidth: true }
                    }

                    // Auto-lock timeout selector
                    ColumnLayout {
                        visible: !backend.encrypted || win.passwordDialogTab === 0
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Auto-lock after inactivity")
                            color: win.textMuted
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: [0, 1, 5, 15, 30]

                                Rectangle {
                                    required property int modelData
                                    objectName: "autoLockChip_" + modelData
                                    height: 28
                                    width: autoLockLbl.implicitWidth + 18
                                    radius: Math.min(4, theme.radius)
                                    readonly property bool active: backend.autoLockMinutes === modelData
                                    color: active ? theme.accent : win.surfaceButton
                                    border.width: 1
                                    border.color: active ? theme.accent : win.borderDefault

                                    Label {
                                        id: autoLockLbl
                                        anchors.centerIn: parent
                                        text: {
                                            var _ = translator.language
                                            return parent.modelData === 0
                                                ? qsTr("Off")
                                                : qsTr("%n min", "", parent.modelData)
                                        }
                                        color: parent.active ? theme.accentForeground : win.textPrimary
                                        font.pixelSize: 12
                                        font.weight: parent.active ? Font.DemiBold : Font.Normal
                                    }
                                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                                    TapHandler { onTapped: backend.autoLockMinutes = modelData }
                                }
                            }
                        }
                    }

                    // Validation / backend error box
                    Rectangle {
                        visible: win.passwordDialogError !== ""
                        Layout.fillWidth: true
                        Layout.preferredHeight: pwdErrLabel.implicitHeight + 14
                        radius: Math.min(4, theme.radius)
                        color: win.dangerBg
                        border.width: 1
                        border.color: win.dangerBorder

                        Label {
                            id: pwdErrLabel
                            anchors.fill: parent
                            anchors.margins: 7
                            text: win.passwordDialogError
                            color: win.dangerText
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                        }
                    }

                    // Dialog buttons
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Item { Layout.fillWidth: true }

                        DialogButton {
                            text: qsTr("Cancel")
                            onClicked: win.closePasswordDialog()
                        }

                        DialogButton {
                            id: passwordDialogSubmitBtn
                            objectName: "passwordDialogSubmitBtn"
                            primary: true
                            text: !backend.encrypted
                                ? qsTr("Encrypt database")
                                : (win.passwordDialogTab === 0 ? qsTr("Update password") : qsTr("Remove password"))
                            onClicked: win.submitPasswordDialog()
                        }
                    }
                }
            }
        }

        // --- Dialog: Ask AI (Text-to-SQL via local llama.cpp) ---
        AiQueryDialog {
            id: aiQueryDialog
            visible: win.aiDialogVisible
            onCloseRequested: win.closeAiDialog()
        }

        // --- Full-Window Lock Screen Overlay ---
        Rectangle {
            id: unlockOverlay
            objectName: "unlockOverlay"
            visible: backend.locked
            anchors.fill: parent
            color: win.surfaceBase
            z: 200

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                onPressed: (mouse) => { mouse.accepted = true }
            }

            DialogPanel {
                id: unlockPanel
                objectName: "unlockPanel"
                anchors.centerIn: parent
                width: Math.min(430, parent.width - 48)
                height: Math.min(parent.height - 48, unlockCol.implicitHeight + 52)

                ColumnLayout {
                    id: unlockCol
                    anchors.fill: parent
                    anchors.margins: 26
                    spacing: 14

                    // Lock badge
                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 54
                        Layout.preferredHeight: 54
                        radius: Math.min(10, theme.radius > 0 ? theme.radius + 4 : 0)
                        color: win.mixColor(win.surfaceCard, theme.accent, theme.light ? 0.14 : 0.20)
                        border.width: 1
                        border.color: theme.accent

                        LockIcon {
                            anchors.centerIn: parent
                            locked: true
                            size: 26
                            color: theme.accent
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Database locked")
                        color: win.textPrimary
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                    }

                    // Database filename pill
                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredHeight: 24
                        Layout.preferredWidth: Math.min(unlockPanel.width - 60, unlockDbLbl.implicitWidth + 18)
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceButton
                        border.width: 1
                        border.color: win.borderDefault

                        Label {
                            id: unlockDbLbl
                            anchors.fill: parent
                            anchors.leftMargin: 9
                            anchors.rightMargin: 9
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            text: backend.databaseName
                            color: win.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: backend.lockNotice !== ""
                            ? backend.lockNotice
                            : qsTr("Enter your password to unlock this database.")
                        color: win.textSecondary
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                    }

                    // Password input box with inline Show/Hide toggle
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        radius: Math.min(4, theme.radius)
                        color: win.surfaceInput
                        border.width: unlockPasswordInput.activeFocus ? 2 : 1
                        border.color: unlockPasswordInput.activeFocus ? theme.accent : win.borderDefault

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 6
                            spacing: 6

                            TextInput {
                                id: unlockPasswordInput
                                objectName: "unlockPasswordInput"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                verticalAlignment: TextInput.AlignVCenter
                                color: win.textPrimary
                                font.pixelSize: 14
                                echoMode: win.showUnlockPassword ? TextInput.Normal : TextInput.Password
                                passwordCharacter: "•"
                                clip: true
                                selectByMouse: true
                                onAccepted: win.submitUnlock()

                                Label {
                                    visible: unlockPasswordInput.text.length === 0
                                    anchors.fill: parent
                                    verticalAlignment: Text.AlignVCenter
                                    text: qsTr("Password")
                                    color: win.textSubtle
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                            }

                            Rectangle {
                                Layout.preferredHeight: 26
                                Layout.preferredWidth: toggleUnlockVisLbl.implicitWidth + 14
                                radius: Math.min(4, theme.radius)
                                color: toggleUnlockHover.hovered ? win.surfaceButtonHover : win.surfaceButton

                                Label {
                                    id: toggleUnlockVisLbl
                                    anchors.centerIn: parent
                                    text: win.showUnlockPassword ? qsTr("Hide") : qsTr("Show")
                                    color: win.textSecondary
                                    font.pixelSize: 11
                                }
                                HoverHandler { id: toggleUnlockHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: win.showUnlockPassword = !win.showUnlockPassword }
                            }
                        }
                    }

                    // Unlock error banner
                    Rectangle {
                        visible: backend.errorMessage !== ""
                        Layout.fillWidth: true
                        Layout.preferredHeight: unlockErrLabel.implicitHeight + 14
                        radius: Math.min(4, theme.radius)
                        color: win.dangerBg
                        border.width: 1
                        border.color: win.dangerBorder

                        Label {
                            id: unlockErrLabel
                            anchors.fill: parent
                            anchors.margins: 7
                            horizontalAlignment: Text.AlignHCenter
                            text: backend.errorMessage
                            color: win.dangerText
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                        }
                    }

                    // Buttons
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        DialogButton {
                            text: qsTr("Open another…")
                            onClicked: backend.openDatabaseDialog()
                        }

                        Item { Layout.fillWidth: true }

                        DialogButton {
                            id: unlockSubmitBtn
                            objectName: "unlockSubmitBtn"
                            primary: true
                            text: qsTr("Unlock")
                            onClicked: win.submitUnlock()
                        }
                    }
                }
            }
        }
    }
}
