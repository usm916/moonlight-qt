import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Layouts 1.3

import InstanceLauncher 1.0
import ComputerModel 1.0
import HostFolderModel 1.0

import ComputerManager 1.0
import StreamingPreferences 1.0
import SystemProperties 1.0
import SdlGamepadKeyNavigation 1.0

ListView {
    property ComputerModel computerModel : createModel()

    readonly property bool canGoBack: folderModel.currentFolder !== ""
    HostFolderModel {
        id: folderModel
        objectName: "folderModel"
        sourceModel: computerModel
        onSaveFailed: {
            errorDialog.text = qsTr("Unable to save folders. Check that your settings location is writable.")
            errorDialog.helpText = ""
            errorDialog.open()
        }
    }

    function goBack() { return folderModel.goBack() }
    function newFolder() {
        folderNameDialog.folderId = ""
        folderNameDialog.parentId = folderModel.currentFolder
        folderNameEdit.text = ""
        folderNameDialog.open()
    }
    function openApps(uuid, name, allApps) {
        if (computerModel.indexForUuid(uuid) < 0) return
        var component = Qt.createComponent("AppView.qml")
        var view = component.createObject(stackView, {"computerUuid": uuid, "objectName": name, "showHiddenGames": allApps})
        stackView.push(view)
    }

    id: pcList
    focus: true
    activeFocusOnTab: true
    topMargin: 20
    bottomMargin: 5
    leftMargin: 16
    rightMargin: 16
    spacing: 6
    clip: true
    readonly property var streamPresets: computerModel ? computerModel.resolutionPresets() : []

    function resolutionText(size) { return size.width + " × " + size.height }
    function showError(message) {
        errorDialog.text = message
        errorDialog.helpText = ""
        errorDialog.open()
    }
    objectName: folderModel.currentPath ? qsTr("Computers") + " / " + folderModel.currentPath : qsTr("Computers")

    Component.onCompleted: {
        // Don't show any highlighted item until interacting with them.
        // We do this here instead of onActivated to avoid losing the user's
        // selection when backing out of a different page of the app.
        currentIndex = -1
    }

    // Note: Any initialization done here that is critical for streaming must
    // also be done in CliStartStreamSegue.qml, since this code does not run
    // for command-line initiated streams.
    StackView.onActivated: {
        // Setup signals on CM
        ComputerManager.computerAddCompleted.connect(addComplete)

        // Highlight the first item if a gamepad is connected
        if (currentIndex === -1 && SdlGamepadKeyNavigation.getConnectedGamepads() > 0) {
            currentIndex = 0
        }
    }

    StackView.onDeactivating: {
        ComputerManager.computerAddCompleted.disconnect(addComplete)
    }

    function pairingComplete(error)
    {
        // Close the PIN dialog
        pairDialog.close()

        // Display a failed dialog if we got an error
        if (error !== undefined) {
            errorDialog.text = error
            errorDialog.helpText = ""
            errorDialog.open()
        }
    }

    function addComplete(success, detectedPortBlocking)
    {
        if (!success) {
            errorDialog.text = qsTr("Unable to connect to the specified PC.")

            if (detectedPortBlocking) {
                errorDialog.text += "\n\n" + qsTr("This PC's Internet connection is blocking Moonlight. Streaming over the Internet may not work while connected to this network.")
            }
            else {
                errorDialog.helpText = qsTr("Click the Help button for possible solutions.")
            }

            errorDialog.open()
        }
    }

    function createModel()
    {
        var model = Qt.createQmlObject('import ComputerModel 1.0; ComputerModel {}', pcList, '')
        model.initialize(ComputerManager)
        model.pairingCompleted.connect(pairingComplete)
        model.desktopLaunchFailed.connect(showError)
        model.connectionTestCompleted.connect(testConnectionDialog.connectionTestComplete)
        return model
    }

    Row {
        anchors.centerIn: parent
        spacing: 5
        visible: pcList.count === 0

        BusyIndicator {
            id: searchSpinner
            visible: !pcList.canGoBack && StreamingPreferences.enableMdns
            running: visible
        }

        Label {
            height: searchSpinner.height
            elide: Label.ElideRight
            text: pcList.canGoBack ? qsTr("This folder is empty.") : StreamingPreferences.enableMdns ? qsTr("Searching for compatible hosts on your local network...")
                                                  : qsTr("Automatic PC discovery is disabled. Add your PC manually.")
            font.pointSize: 20
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.Wrap
        }
    }

    model: folderModel

    delegate: ItemDelegate {
        id: pcRow
        objectName: model.isFolder ? "folderTile" : "pcTile"
        width: pcList.width - pcList.leftMargin - pcList.rightMargin
        height: Math.max(64, implicitHeight)
        highlighted: pcList.activeFocus && pcList.currentItem === this
        Accessible.name: hostName

        property alias pcContextMenu : pcContextMenuLoader.item
        readonly property size savedResolution: model.isFolder ? Qt.size(0, 0) : model.streamResolution
        readonly property string hostId: model.hostId
        readonly property string hostName: model.name

        contentItem: RowLayout {
            spacing: 12

            Image {
                visible: model.isFolder
                source: "qrc:/res/folder.svg"
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                sourceSize.width: 28
                sourceSize.height: 28
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    text: model.name
                    font.bold: true
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    visible: !model.isFolder
                    text: model.statusUnknown ? qsTr("Checking status…") :
                          !model.online ? qsTr("Offline") :
                          !model.paired ? qsTr("Not paired") : qsTr("Online")
                    font.pointSize: pcRow.font.pointSize * 0.85
                    elide: Text.ElideRight
                }
            }

            ComboBox {
                id: resolutionCombo
                objectName: "hostResolutionCombo"
                visible: !model.isFolder
                Layout.preferredWidth: pcList.width >= 600 ? 178 : Math.max(80, pcList.width / 4)
                Accessible.name: qsTr("Resolution for %1").arg(pcRow.hostName)
                textRole: "label"
                property var choices: {
                    const items = [{label: qsTr("Use Global Resolution"), width: 0, height: 0}]
                    for (let size of pcList.streamPresets) {
                        items.push({label: pcList.resolutionText(size), width: size.width, height: size.height})
                    }
                    items.push({label: qsTr("Custom…")})
                    return items
                }
                // The model role is on the row because ComboBox has its own model.
                property int savedIndex: {
                    const size = pcRow.savedResolution
                    if (size.width <= 0) {
                        return 0
                    }
                    for (let i = 1; i < choices.length - 1; i++) {
                        if (choices[i].width === size.width && choices[i].height === size.height) {
                            return i
                        }
                    }
                    return choices.length - 1
                }
                model: choices
                currentIndex: savedIndex
                onSavedIndexChanged: currentIndex = savedIndex
                displayText: pcRow.savedResolution.width > 0 ?
                             pcList.resolutionText(pcRow.savedResolution) : qsTr("Resolution")

                onActivated: function(choiceIndex) {
                    if (choiceIndex === choices.length - 1) {
                        currentIndex = savedIndex
                        customResolutionDialog.edit(pcRow.hostId, pcRow.savedResolution)
                    } else {
                        const selected = choices[choiceIndex]
                        if (!computerModel.setStreamResolution(pcRow.hostId, selected.width, selected.height)) {
                            currentIndex = savedIndex
                        }
                    }
                }
            }

            Button {
                objectName: "launchDesktopButton"
                visible: !model.isFolder
                text: qsTr("Desktop")
                Accessible.name: qsTr("Launch Desktop on %1").arg(pcRow.hostName)
                enabled: model.online && model.paired && model.serverSupported
                onClicked: {
                    const session = computerModel.createDesktopSession(computerModel.indexForUuid(pcRow.hostId))
                    if (session) {
                        const component = Qt.createComponent("StreamSegue.qml")
                        stackView.push(component.createObject(stackView, {
                            "appName": text, "session": session, "isResume": model.busy
                        }))
                    }
                }
            }
        }

        Keys.onDownPressed: pcList.incrementCurrentIndex()
        Keys.onUpPressed: {
            if (pcList.currentIndex > 0) {
                pcList.decrementCurrentIndex()
            } else {
                nextItemInFocusChain(false).forceActiveFocus(Qt.TabFocus)
            }
        }
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()

        Loader {
            id: pcContextMenuLoader
            asynchronous: true
            sourceComponent: NavigableMenu {
                id: pcContextMenu
                initiator: pcContextMenuLoader.parent
                NavigableMenuItem {
                    text: qsTr("Open Folder")
                    visible: model.isFolder
                    onTriggered: folderModel.openFolder(model.folderId)
                }
                NavigableMenuItem {
                    text: qsTr("Rename Folder")
                    visible: model.isFolder
                    onTriggered: {
                        folderNameDialog.folderId = model.folderId
                        folderNameDialog.parentId = folderModel.currentFolder
                        folderNameEdit.text = model.name
                        folderNameDialog.open()
                    }
                }
                NavigableMenuItem {
                    text: qsTr("Delete Folder")
                    visible: model.isFolder
                    onTriggered: {
                        deleteFolderDialog.folderId = model.folderId
                        deleteFolderDialog.folderName = model.name
                        deleteFolderDialog.open()
                    }
                }
                NavigableMenuItem {
                    text: qsTr("Move to Folder...")
                    visible: !model.isFolder
                    onTriggered: {
                        movePcDialog.pcUuid = model.uuid
                        moveDestination.currentIndex = 0
                        movePcDialog.open()
                    }
                }
                NavigableMenuItem {
                    objectName: "openHostInNewWindow"
                    text: qsTr("Open in New Window")
                    ToolTip.text: qsTr("Uses a temporary copy of your settings. Changes apply to the new window only.")
                    ToolTip.visible: hovered
                    ToolTip.delay: 1000
                    visible: !model.isFolder && model.online && model.paired && model.serverSupported
                    onTriggered: {
                        var error = InstanceLauncher.openHost(model.uuid, model.name)
                        if (error) {
                            errorDialog.text = error
                            errorDialog.helpText = ""
                            errorDialog.open()
                        }
                    }
                }
                MenuItem {
                    text: qsTr("PC Status: %1").arg(model.online ? qsTr("Online") : qsTr("Offline"))
                    font.bold: true
                    enabled: false
                    height: visible ? implicitHeight : 0
                    visible: !model.isFolder
                }
                NavigableMenuItem {
                    text: qsTr("View All Apps")
                    onTriggered: {
                        pcList.openApps(model.uuid, model.name, true)
                    }
                    visible: !model.isFolder && model.online && model.paired
                }
                NavigableMenuItem {
                    text: qsTr("Wake PC")
                    onTriggered: computerModel.wakeComputer(computerModel.indexForUuid(model.uuid))
                    visible: !model.isFolder && !model.online && model.wakeable
                }
                NavigableMenuItem {
                    text: qsTr("Test Network")
                    visible: !model.isFolder
                    onTriggered: {
                        computerModel.testConnectionForComputer(computerModel.indexForUuid(model.uuid))
                        testConnectionDialog.open()
                    }
                }

                NavigableMenuItem {
                    text: qsTr("Rename PC")
                    visible: !model.isFolder
                    onTriggered: {
                        renamePcDialog.pcUuid = model.uuid
                        renamePcDialog.originalName = model.name
                        renamePcDialog.open()
                    }
                }
                NavigableMenuItem {
                    text: qsTr("Delete PC")
                    visible: !model.isFolder
                    onTriggered: {
                        deletePcDialog.pcUuid = model.uuid
                        deletePcDialog.pcName = model.name
                        deletePcDialog.open()
                    }
                }
                NavigableMenuItem {
                    text: qsTr("View Details")
                    visible: !model.isFolder
                    onTriggered: {
                        showPcDetailsDialog.pcDetails = model.details
                        showPcDetailsDialog.open()
                    }
                }
            }
        }

        onClicked: {
            pcList.currentIndex = index
            if (model.isFolder) {
                folderModel.openFolder(model.folderId)
                return
            }
            if (model.online) {
                if (!model.serverSupported) {
                    errorDialog.text = qsTr("The version of GeForce Experience on %1 is not supported by this build of Moonlight. You must update Moonlight to stream from %1.").arg(model.name)
                    errorDialog.helpText = ""
                    errorDialog.open()
                }
                else if (model.paired) {
                    // go to game view
                    pcList.openApps(model.uuid, model.name, false)
                }
                else {
                    var pin = computerModel.generatePinString()

                    // Kick off pairing in the background
                    computerModel.pairComputer(computerModel.indexForUuid(model.uuid), pin)

                    // Display the pairing dialog
                    pairDialog.pin = pin
                    pairDialog.open()
                }
            } else if (!model.online) {
                // Using open() here because it may be activated by keyboard
                pcContextMenu.open()
            }
        }

        onPressAndHold: {
            // popup() ensures the menu appears under the mouse cursor
            if (pcContextMenu.popup) {
                pcContextMenu.popup()
            }
            else {
                // Qt 5.9 doesn't have popup()
                pcContextMenu.open()
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.RightButton;
            onClicked: {
                parent.pressAndHold()
            }
        }

        Keys.onMenuPressed: {
            // We must use open() here so the menu is positioned on
            // the ItemDelegate and not where the mouse cursor is
            pcContextMenu.open()
        }

        Keys.onDeletePressed: {
            if (model.isFolder) {
                deleteFolderDialog.folderId = model.folderId
                deleteFolderDialog.folderName = model.name
                deleteFolderDialog.open()
                return
            }
            deletePcDialog.pcUuid = model.uuid
            deletePcDialog.pcName = model.name
            deletePcDialog.open()
        }
    }

    NavigableDialog {
        width: Math.min(implicitWidth, Math.max(240, pcList.width - 32))
        id: customResolutionDialog
        objectName: "customResolutionDialog"
        title: qsTr("Enter Custom Resolution")
        standardButtons: Dialog.Ok | Dialog.Cancel
        property string hostId

        function edit(id, size) {
            hostId = id
            widthField.text = size.width > 0 ? size.width.toString() : StreamingPreferences.width.toString()
            heightField.text = size.height > 0 ? size.height.toString() : StreamingPreferences.height.toString()
            open()
        }

        function updateSaveButton() {
            const saveButton = standardButton(Dialog.Ok)
            if (saveButton) {
                saveButton.enabled = widthField.acceptableInput && heightField.acceptableInput
            }
        }

        function saveIfValid() {
            if (widthField.acceptableInput && heightField.acceptableInput) {
                accept()
            }
        }

        onOpened: {
            updateSaveButton()
            widthField.forceActiveFocus()
            widthField.selectAll()
        }

        onAccepted: {
            if (widthField.acceptableInput && heightField.acceptableInput) {
                computerModel.setStreamResolution(hostId, parseInt(widthField.text, 10), parseInt(heightField.text, 10))
            }
        }

        contentItem: RowLayout {
            spacing: 8

            TextField {
                id: widthField
                Layout.fillWidth: true
                Layout.preferredWidth: 130
                Layout.minimumWidth: 64
                objectName: "resolutionWidth"
                placeholderText: qsTr("Width")
                Accessible.name: placeholderText
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 256; top: 8192 }
                onAcceptableInputChanged: customResolutionDialog.updateSaveButton()
                onAccepted: customResolutionDialog.saveIfValid()
            }

            Label { text: "×" }

            TextField {
                id: heightField
                Layout.fillWidth: true
                Layout.preferredWidth: 130
                Layout.minimumWidth: 64
                objectName: "resolutionHeight"
                placeholderText: qsTr("Height")
                Accessible.name: placeholderText
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 256; top: 8192 }
                onAcceptableInputChanged: customResolutionDialog.updateSaveButton()
                onAccepted: customResolutionDialog.saveIfValid()
            }
        }
    }

    ErrorMessageDialog {
        id: errorDialog
        objectName: "pcErrorDialog"

        // Using Setup-Guide here instead of Troubleshooting because it's likely that users
        // will arrive here by forgetting to enable GameStream or not forwarding ports.
        helpUrl: "https://github.com/moonlight-stream/moonlight-docs/wiki/Setup-Guide"
    }

    NavigableMessageDialog {
        id: pairDialog
        objectName: "pairDialog"
        closePolicy: Popup.CloseOnEscape

        // don't allow edits to the rest of the window while open
        property string pin : "0000"
        text:qsTr("Please enter %1 on your host PC. This dialog will close when pairing is completed.").arg(pin)+"\n\n"+
             qsTr("If your host PC is running Sunshine, navigate to the Sunshine web UI to enter the PIN.")
        standardButtons: Dialog.Cancel
        onRejected: {
            // FIXME: We should interrupt pairing here
        }
    }

    NavigableMessageDialog {
        id: deletePcDialog
        objectName: "deletePcDialog"
        // don't allow edits to the rest of the window while open
        property string pcUuid : ""
        property string pcName : ""
        text: qsTr("Are you sure you want to remove '%1'?").arg(pcName)
        standardButtons: Dialog.Yes | Dialog.No

        onAccepted: {
            computerModel.deleteComputer(computerModel.indexForUuid(pcUuid))
        }
    }

    NavigableMessageDialog {
        id: testConnectionDialog
        objectName: "testConnectionDialog"
        closePolicy: Popup.CloseOnEscape
        standardButtons: Dialog.Ok

        onAboutToShow: {
            testConnectionDialog.text = qsTr("Moonlight is testing your network connection to determine if any required ports are blocked.") + "\n\n" + qsTr("This may take a few seconds…")
            showSpinner = true
        }

        function connectionTestComplete(result, blockedPorts)
        {
            if (result === -1) {
                text = qsTr("The network test could not be performed because none of Moonlight's connection testing servers were reachable from this PC. Check your Internet connection or try again later.")
                imageSrc = "qrc:/res/baseline-warning-24px.svg"
            }
            else if (result === 0) {
                text = qsTr("This network does not appear to be blocking Moonlight. If you still have trouble connecting, check your PC's firewall settings.") + "\n\n" + qsTr("If you are trying to stream over the Internet, install the Moonlight Internet Hosting Tool on your gaming PC and run the included Internet Streaming Tester to check your gaming PC's Internet connection.")
                imageSrc = "qrc:/res/baseline-check_circle_outline-24px.svg"
            }
            else {
                text = qsTr("Your PC's current network connection seems to be blocking Moonlight. Streaming over the Internet may not work while connected to this network.") + "\n\n" + qsTr("The following network ports were blocked:") + "\n"
                text += blockedPorts
                imageSrc = "qrc:/res/baseline-error_outline-24px.svg"
            }

            // Stop showing the spinner and show the image instead
            showSpinner = false
        }
    }

    NavigableDialog {
        id: renamePcDialog
        objectName: "renamePcDialog"
        property string label: qsTr("Enter the new name for this PC:")
        property string originalName
        property string pcUuid : "";

        standardButtons: Dialog.Ok | Dialog.Cancel

        onOpened: {
            // Force keyboard focus on the textbox so keyboard navigation works
            editText.forceActiveFocus()
        }

        onClosed: {
            editText.clear()
        }

        onAccepted: {
            if (editText.text) {
                computerModel.renameComputer(computerModel.indexForUuid(pcUuid), editText.text)
            }
        }

        ColumnLayout {
            Label {
                text: renamePcDialog.label
                font.bold: true
            }

            TextField {
                id: editText
                objectName: "editText"
                placeholderText: renamePcDialog.originalName
                Layout.fillWidth: true
                focus: true

                Keys.onReturnPressed: {
                    renamePcDialog.accept()
                }

                Keys.onEnterPressed: {
                    renamePcDialog.accept()
                }
            }
        }
    }

    NavigableMessageDialog {
        id: showPcDetailsDialog
        property string pcDetails : "";
        text: showPcDetailsDialog.pcDetails
        imageSrc: "qrc:/res/baseline-help_outline-24px.svg"
        standardButtons: Dialog.Ok
    }

    NavigableDialog {
        id: folderNameDialog
        objectName: "folderNameDialog"
        property string folderId: ""
        property string parentId: ""
        title: folderId ? qsTr("Rename Folder") : qsTr("New Folder")
        width: Math.min(implicitWidth, pcList.width - 32)
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: { folderNameEdit.forceActiveFocus(); folderNameEdit.selectAll() }
        onAccepted: {
            if (folderId) folderModel.renameFolder(folderId, folderNameEdit.text)
            else folderModel.createFolder(folderNameEdit.text)
        }
        onAboutToShow: updateValidity()
        function updateValidity() {
            if (standardButton(Dialog.Ok))
                standardButton(Dialog.Ok).enabled = folderModel.validName(folderNameEdit.text, parentId, folderId)
        }
        contentItem: ColumnLayout {
            TextField {
                id: folderNameEdit
                objectName: "folderNameEdit"
                Layout.preferredWidth: 320
                Layout.fillWidth: true
                placeholderText: qsTr("Folder name")
                onTextChanged: folderNameDialog.updateValidity()
                Keys.onReturnPressed: {
                    if (folderModel.validName(text, folderNameDialog.parentId, folderNameDialog.folderId)) folderNameDialog.accept()
                }
                Keys.onEnterPressed: {
                    if (folderModel.validName(text, folderNameDialog.parentId, folderNameDialog.folderId)) folderNameDialog.accept()
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Use a unique name without slashes or backslashes.")
            }
        }
    }

    NavigableMessageDialog {
        id: deleteFolderDialog
        objectName: "deleteFolderDialog"
        property string folderId: ""
        property string folderName: ""
        text: qsTr("Delete folder '%1'? Its PCs and subfolders will move to the parent folder. PC registration and pairing will be kept.").arg(folderName)
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: folderModel.deleteFolder(folderId)
    }

    NavigableDialog {
        id: movePcDialog
        objectName: "movePcDialog"
        property string pcUuid: ""
        title: qsTr("Move PC to Folder")
        width: Math.min(implicitWidth, pcList.width - 32)
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: moveDestination.forceActiveFocus()
        onAccepted: {
            if (moveDestination.currentIndex >= 0)
                folderModel.moveComputer(pcUuid, folderModel.destinations[moveDestination.currentIndex].folderId)
        }
        contentItem: ComboBox {
            id: moveDestination
            objectName: "moveDestination"
            implicitWidth: 400
            model: folderModel.destinations
            textRole: "label"
        }
    }

    ScrollBar.vertical: ScrollBar {}
}
