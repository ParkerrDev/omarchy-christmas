pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons as Commons
import "snow"

Item {
  id: root
  property var shell: null
  property url fieldUrl: ""
  property bool failed: false
  property string pending: ""
  readonly property bool busy: builder.running || change.running
  readonly property string mode: choice.mode
  readonly property string directory: decodeURIComponent(String(Qt.resolvedUrl(".")).slice(7))

  Choice { id: choice }
  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  function fail() {
    failed = true
    Quickshell.execDetached(["notify-send", "Christmas Mode", strings.t("error").replace(/[<>]/g, "")])
  }

  function select(mode) {
    if (!["off", "snow", "christmas"].includes(mode)) return "invalid"
    if (busy) return "busy"
    failed = false
    pending = mode
    if (mode !== "off" && !fieldUrl.toString()) builder.running = true
    else apply()
    return "ok"
  }

  function lightField() {
    const light = Qt.resolvedUrl("snow/LightField.qml")
    if (fieldUrl.toString() === light.toString()) {
      fieldUrl = ""
      fail()
    } else {
      fieldUrl = light
    }
  }

  function apply() {
    change.command = ["timeout", "-k", "2", "85", "python3", "-IB", root.directory + "control.py", pending]
    change.running = true
  }

  Component.onCompleted: {
    if (choice.mode !== "off") builder.running = true
  }

  Process {
    id: builder
    command: ["timeout", "-k", "2", "75", "bash", root.directory + "snow/build"]
    stdout: StdioCollector { id: result; waitForEnd: true }
    onExited: function(code) {
      const path = result.text.trim()
      if (code !== 0 || !path.endsWith("/Field.qml")) {
        root.lightField()
      } else {
        root.fieldUrl = "file://" + path.split("/").map(encodeURIComponent).join("/")
      }
      if (root.pending) root.apply()
    }
  }

  Process {
    id: change
    onExited: function(code) {
      choice.refresh()
      if (code !== 0) root.fail()
    }
  }

  Loader {
    id: overlay
    active: choice.mode !== "off" && root.fieldUrl.toString() !== "" && !root.shell?.sessionLocked
    sourceComponent: Storm {
      fieldUrl: root.fieldUrl
      onFailed: Qt.callLater(root.lightField)
    }
  }

  Commons.ShellIpc {
    target: "io.github.parkerrdev.christmas"
    function set(mode: string): string { return root.select(mode) }
    function status(): string {
      return root.failed ? "error" : root.busy ? "busy" : choice.mode
    }
  }
}
