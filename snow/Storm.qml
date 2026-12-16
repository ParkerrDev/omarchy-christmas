pragma ComponentBehavior: Bound
import QtQuick
import "Geometry.js" as Geometry
import Quickshell
import Quickshell.Io
import Quickshell.Hyprland
import Quickshell.Wayland

Item {
  id: root
  required property url fieldUrl
  signal failed()

  readonly property var defaults: ({
    density: 0.5,
    flakeSize: 1.0,
    fallSpeed: 1.0,
    wind: 0.3,
    windDirection: 1,
    behindWindows: true,
    crystals: true,
    nearFlakes: true,
    piles: true,
    pileSpeed: 1.0,
    windowPileMax: 14,
    groundPileMax: 14,
    landOnWindows: 0.35,
    dropOnMove: true,
    cursor: true,
    cursorStrength: 0.6,
    frost: true,
    frostAfter: 180,
    frostStrength: 0.6,
    fps: 30,
    idleFps: 20,
    screens: [],
    headless: false
  })
  property var config: defaults

  FileView {
    id: settingsFile
    path: Quickshell.env("HOME") + "/.config/omarchy-christmas/settings.json"
    preload: false
    watchChanges: true
    printErrors: false
    onFileChanged: {
      settingsDelay.restart()
      watchChanges = false
      watchChanges = true
    }
  }

  Timer {
    id: settingsDelay
    interval: 120
    onTriggered: {
      if (reader.running) restart()
      else reader.running = true
    }
  }
  Process {
    id: reader
    running: true
    command: ["timeout", "-k", "1", "3", "python3", "-IB", decodeURIComponent(String(Qt.resolvedUrl("settings.py")).slice(7))]
    stdout: StdioCollector { id: document; waitForEnd: true }
    onExited: function(code) { root.applySettings(code === 0 ? document.text : "") }
  }

  function applySettings(text) {
    let merged = {}
    for (let k in defaults) merged[k] = defaults[k]
    if (text && text.length <= 16384) {
      try {
        let given = JSON.parse(text)
        if (!given || typeof given !== "object" || Array.isArray(given)) given = {}
        for (let key in given) {
          if (!Object.prototype.hasOwnProperty.call(defaults, key)) continue
          if (typeof given[key] === "number" && !Number.isFinite(given[key])) continue
          if (typeof given[key] === typeof defaults[key] && Array.isArray(given[key]) === Array.isArray(defaults[key])) merged[key] = given[key]
        }
      } catch (e) {
        console.warn("snow: settings.json is not valid JSON; using the defaults")
      }
    }
    config = merged
    settingsRead = true
  }

  function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)) }

  readonly property real startedAt: Date.now() / 1000
  property real now: 0
  property int visibleScreens: 0
  readonly property bool running: visibleScreens > 0
  readonly property int fps: Math.round(clamp(userIdle ? Number(config.idleFps) : Number(config.fps), 10, 240))

  Timer {
    id: ticker
    interval: Math.max(4, Math.floor(1000 / root.fps))
    repeat: true
    running: root.running
    triggeredOnStart: true
    onTriggered: root.step()
  }

  property real lastStep: 0
  function step() {
    let t = Date.now() / 1000 - startedAt
    let dt = clamp(t - lastStep, 0, 0.1)
    lastStep = t
    if (pointerVX !== 0 || pointerVY !== 0) stepPointer(dt)
    if (frost !== frostTarget) stepFrost(dt)
    now = t
  }


  // Quickshell's IdleMonitor keeps the timeout it started with, so it is
  // made again whenever the setting changes.
  readonly property int idleTimeout: Math.max(10, Number(config.frostAfter))
  property bool settingsRead: false
  readonly property var idleMonitor: idleLoader.item
  readonly property bool userIdle: idleMonitor?.isIdle ?? false
  onIdleTimeoutChanged: if (idleLoader.active) { idleLoader.active = false; idleLoader.active = Qt.binding(function() { return root.settingsRead }) }
  Loader {
    id: idleLoader
    active: root.settingsRead
    sourceComponent: Component {
      IdleMonitor {
        enabled: true
        timeout: root.idleTimeout
        respectInhibitors: true
      }
    }
  }
  property real frost: 0
  readonly property real frostTarget: config.frost && userIdle ? clamp(Number(config.frostStrength), 0, 1) : 0
  function stepFrost(dt) {
    let target = frostTarget
    if (Math.abs(target - frost) < 0.002) { frost = target; return }
    // Grows slowly (about half a minute), melts in a couple of seconds.
    let tau = target > frost ? 28 : 1.6
    frost += (target - frost) * (1 - Math.exp(-dt / tau))
  }

  // The layers take no input, so the pointer is read from Hyprland's socket
  // (omarchy-flurry's approach): 40 times a second while it moves, 4 times a
  // second while it rests. The focused window comes in the same reply, so a
  // window being dragged is seen at once.
  readonly property string hyprSocket: {
    let dir = Quickshell.env("XDG_RUNTIME_DIR"), sig = Quickshell.env("HYPRLAND_INSTANCE_SIGNATURE")
    return dir && sig ? dir + "/hypr/" + sig + "/.socket.sock" : ""
  }
  readonly property bool wantsPointer: running && hyprSocket !== ""
  property real pointerX: -10000
  property real pointerY: -10000
  property real pointerVX: 0
  property real pointerVY: 0
  property real pointerAt: 0
  property real pointerMovedAt: 0
  property var focusRect: null
  function stepPointer(dt) {
    if (dt <= 0) return
    let k = Math.exp(-dt * 3.0)
    if (Math.abs(pointerVX) + Math.abs(pointerVY) > 2) { pointerVX *= k; pointerVY *= k }
    else { pointerVX = 0; pointerVY = 0 }
  }

  function takePointer(x, y) {
    let t = Date.now() / 1000
    if (pointerAt > 0 && (x !== pointerX || y !== pointerY)) {
      let dt = Math.max(t - pointerAt, 0.016)
      let vx = clamp((x - pointerX) / dt, -2000, 2000), vy = clamp((y - pointerY) / dt, -2000, 2000)
      pointerVX = pointerVX * 0.5 + vx * 0.5
      pointerVY = pointerVY * 0.5 + vy * 0.5
      pointerMovedAt = t
    }
    pointerX = x
    pointerY = y
    pointerAt = t
  }

  // Reads "{x, y}" then the active window object, as Hyprland sends them.
  function takeReply(text) {
    let cx = /"x":\s*(-?\d+(?:\.\d+)?)/.exec(text), cy = /"y":\s*(-?\d+(?:\.\d+)?)/.exec(text)
    if (!cx || !cy) return false
    let second = text.indexOf("{", text.indexOf("}") + 1)
    if (second < 0) return false
    let rest = text.substring(second)
    if (/^\{\s*\}/.test(rest)) { focusRect = null; takePointer(Number(cx[1]), Number(cy[1])); return true }
    let size = /"size":\s*\[\s*(-?\d+),\s*(-?\d+)\s*\]/.exec(rest)
    if (!size) return false
    let addr = /"address":\s*"0x([0-9a-fA-F]+)"/.exec(rest), at = /"at":\s*\[\s*(-?\d+),\s*(-?\d+)\s*\]/.exec(rest)
    if (addr && at) {
      let id = addr[1].toLowerCase(), x = +at[1], y = +at[2], w = +size[1], h = +size[2]
      let f = focusRect
      if (!f || f.addr !== id || f.x !== x || f.y !== y || f.w !== w || f.h !== h) {
        focusRect = {addr:id, x:x, y:y, w:w, h:h}
        if (f && (f.w !== w || f.h !== h)) resizeRefresh.start()
      }
    } else focusRect = null
    takePointer(Number(cx[1]), Number(cy[1]))
    return true
  }

  Socket {
    id: pointerSocket
    path: root.hyprSocket
    property string buf: ""
    onConnectedChanged: {
      if (connected) {
        buf = ""
        write("[[BATCH]]j/cursorpos;j/activewindow")
        flush()
      } else if (buf !== "") {
        root.takeReply(buf)
        buf = ""
      }
    }
    parser: SplitParser {
      splitMarker: ""
      onRead: function(chunk) {
        pointerSocket.buf += String(chunk)
        if (pointerSocket.buf.length > 65536) { pointerSocket.buf = ""; pointerSocket.connected = false; return }
        if (root.takeReply(pointerSocket.buf)) { pointerSocket.buf = ""; pointerSocket.connected = false }
      }
    }
  }
  Timer {
    interval: Date.now() / 1000 - root.pointerMovedAt < 1 ? 25 : 220
    repeat: true
    running: root.wantsPointer
    onTriggered: {
      interval = Date.now() / 1000 - root.pointerMovedAt < 1 ? 25 : 220
      if (pointerSocket.connected) pointerSocket.connected = false
      pointerSocket.connected = true
    }
  }

  property var style: Geometry.style("")
  signal windowClosed(string addr)
  signal layoutChanged()

  // Query decoration settings together, only at startup or config changes.
  Process {
    id: readStyle
    command: ["hyprctl", "--batch", "j/getoption plugin:hyprbars:enabled;j/getoption plugin:hyprbars:workspace_tag;j/getoption decoration:rounding;j/getoption plugin:hyprbars:bar_height;j/getoption animations:enabled;j/animations;j/getoption decoration:rounding_power"]
    running: true
    stdout: StdioCollector {
      onStreamFinished: {
        root.style = Geometry.style(text)
      }
    }
  }
  function refresh() {
    Hyprland.refreshToplevels()
    Hyprland.refreshMonitors()
    Qt.callLater(root.layoutChanged)
  }
  Connections {
    target: Hyprland
    function onRawEvent(event) {
      switch (event.name) {
      case "configreloaded": readStyle.running = true; break
      case "closewindow": root.windowClosed(String(event.data).replace(/^0x/, "").toLowerCase()); break
      case "openwindow": case "movewindowv2": case "changefloatingmode": case "fullscreen":
      case "workspacev2": case "focusedmonv2": case "moveworkspacev2": case "activespecial":
      case "activespecialv2": case "minimized": case "activewindowv2": case "pin":
      case "monitoraddedv2": case "monitorremoved": break
      default: return
      }
      root.focusRect = null
      refreshSoon.start()
    }
  }
  Timer { id: refreshSoon; interval: 5; onTriggered: root.refresh() }
  Timer { id: resizeRefresh; interval: 42; onTriggered: root.refresh() }
  Component.onCompleted: refresh()

  // Compositor replies arrive asynchronously. Coalesce all the changed
  // rectangles from one IPC batch before rebuilding the collision surfaces.
  Instantiator {
    model: Hyprland.toplevels
    delegate: Connections {
      required property var modelData
      target: modelData
      function onLastIpcObjectChanged() { Qt.callLater(root.layoutChanged) }
    }
    onObjectAdded: Qt.callLater(root.layoutChanged)
    onObjectRemoved: Qt.callLater(root.layoutChanged)
  }

  readonly property var snowScreens: {
    let all = Quickshell.screens, out = [], names = config.screens
    for (let i = 0; i < all.length; i++) {
      let name = String(all[i].name)
      if (names.length > 0 ? names.indexOf(name) >= 0 : (config.headless || name.indexOf("HEADLESS") !== 0)) out.push(all[i])
    }
    return out
  }

  Variants {
    model: root.settingsRead ? root.snowScreens : []
    SnowScreen {
      required property var modelData
      screen: modelData
      shell: root
    }
  }
}
