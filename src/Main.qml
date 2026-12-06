import QtQuick

// The window exists only while it is wanted. While a Battle.net game runs, the
// app has nothing to show for hours, so the window is destroyed (freeing its
// graphics memory) and made again when it is needed.
QtObject {
    id: app

    property var window: null
    property bool couch: backend.couchAtStart()

    function open() {
        if (window) {
            window.bringBack()
            return
        }
        const started = Date.now()
        window = windowComponent.createObject(null, { "couch": app.couch })
        window.couchChanged.connect(function() { app.couch = app.window.couch })
        window.leaveRequested.connect(app.close)
        theme.active = true
        backend.note("window created in " + (Date.now() - started) + " ms")
    }

    function close() {
        if (!window)
            return
        window.destroy()
        window = null
        backend.setWindowActive(false)
        theme.active = false
        gc()
        backend.trimMemory()
        backend.note("window destroyed to free memory")
    }

    property Component windowComponent: Component { GamesWindow {} }

    property Connections events: Connections {
        target: backend
        // Steam games need nothing more from us; a Battle.net or Heroic game
        // does, so the window goes away until there is nothing left to do.
        function onLaunched(supervised) { if (supervised) app.close(); else Qt.quit() }
        function onSessionEnded(ok) {
            // A Battle.net kept ready for the next game needs this process to
            // stop it when the time is up, so the app waits there without a window.
            if (ok) { if (!backend.supervising()) Qt.quit(); return }
            app.open()
        }
        function onKeepEnded() { if (!app.window && !backend.supervising()) Qt.quit() }
        // The controller's hotkey pressed while the window has the focus.
        function onCloseRequested() { if (app.window) app.window.leave() }
        function onHandedOver() { if (!backend.supervising()) Qt.quit() }
        // A second copy of the app asked for the window.
        // A copy started with --couch, or the controller's hotkey, may also ask for couch mode.
        function onShowRequested(source) {
            if (source === "couch" || (source === "controller" && backend.couchForController()))
                app.couch = true
            app.open()
            if (app.window) app.window.couch = app.couch
        }
    }

    Component.onCompleted: open()
}
