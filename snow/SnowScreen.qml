import QtQuick
import "Geometry.js" as Geometry
import Quickshell
import Quickshell.Hyprland
import Quickshell.Wayland

// Empty input mask and no keyboard focus. See NOTICE for omarchy-flurry.
PanelWindow {
  id: win

  required property var shell

  readonly property var monitor: Hyprland.monitorFor(screen)
  readonly property var mon: monitor && monitor.lastIpcObject ? monitor.lastIpcObject : null
  onMonChanged: Qt.callLater(collect)
  readonly property var active: monitor ? monitor.activeWorkspace : null
  readonly property string workspaceName: active ? active.name : ""
  onWorkspaceNameChanged: Qt.callLater(collect)
  onWidthChanged: Qt.callLater(collect)
  onHeightChanged: Qt.callLater(collect)
  onOriginXChanged: Qt.callLater(collect)
  onOriginYChanged: Qt.callLater(collect)
  function reservedSide(i) {
    let r = mon ? mon.reserved : null
    let v = r && r.length > i ? Number(r[i]) : 0
    return isFinite(v) && v > 0 ? Math.min(Math.round(v), 400) : 0
  }
  readonly property int resLeft: reservedSide(0)
  readonly property int resTop: reservedSide(1)
  readonly property int resRight: reservedSide(2)
  readonly property int resBottom: reservedSide(3)
  // The surface's top left corner in Hyprland's layout coordinates.
  readonly property real originX: (screen ? screen.x : 0) + resLeft
  readonly property real originY: (screen ? screen.y : 0) + resTop

  property bool fullscreenApp: false
  property bool fullscreenNow: false
  onFullscreenNowChanged: Qt.callLater(function() { win.fullscreenApp = win.fullscreenNow })

  color: "transparent"
  visible: !fullscreenApp
  exclusionMode: ExclusionMode.Ignore
  anchors { top: true; bottom: true; left: true; right: true }
  margins.top: win.resTop
  margins.left: win.resLeft
  margins.right: win.resRight
  margins.bottom: win.resBottom
  WlrLayershell.namespace: "christmas-snow"
  WlrLayershell.layer: WlrLayer.Top
  WlrLayershell.keyboardFocus: WlrKeyboardFocus.None
  mask: Region {}

  // Counted in shell.visibleScreens while shown: the clock stops when no screen shows snow.
  property bool counted: false
  function count(on) { if (on !== counted) { counted = on; shell.visibleScreens += on ? 1 : -1 } }
  onVisibleChanged: count(visible)
  Component.onCompleted: {
    count(visible)
    Qt.callLater(collect)
  }
  Component.onDestruction: count(false)

  // The windows on this screen's active workspace (and open special
  // workspace), front first, in surface coordinates.
  function collect() {
    if (!shell || !monitor || !workspaceName || !field) return
    let all = Hyprland.toplevels.values, out = [], fs = false
    let focus = shell.focusRect, style = shell.style
    for (let i = 0; i < all.length; i++) {
      let ipc = all[i].lastIpcObject
      if (!ipc || !ipc.at || !ipc.size || ipc.hidden || ipc.mapped === false) continue
      let special = mon && Geometry.sameWorkspace(mon.specialWorkspace, ipc.workspace)
      if (!special && !Geometry.sameWorkspace(active, ipc.workspace)
          && !(ipc.pinned && ipc.monitor === monitor.id)) continue
      if ((Number(ipc.fullscreen) & 2) !== 0) fs = true
      if (out.length >= 24) continue
      let addr = String(ipc.address || "").replace(/^0x/, "").toLowerCase()
      if (!addr) continue
      let x = +ipc.at[0], y = +ipc.at[1], w = +ipc.size[0], h = +ipc.size[1]
      if (focus && focus.addr === addr) { x = focus.x; y = focus.y; w = focus.w; h = focus.h }
      if (!isFinite(x+y+w+h) || w < 8 || h < 8 || w > 32768 || h > 32768) continue
      if (x+w < originX || x > originX+width || y+h < originY || y > originY+height) continue
      let inset = Geometry.topInset(ipc, style)
      let z = (special ? -1000 : ipc.floating ? 0 : 1000) + Number(ipc.focusHistoryID || 0)
      out.push({addr:addr, x:x-originX, y:y-originY-inset, w:w, h:h+inset, z:z, pinned:!!ipc.pinned,
                radius:style.rounding, power:style.power})
    }
    out.sort(function(a,b) { return a.z-b.z })
    fullscreenNow = fs
    let c = style.curve
    field.sync(out, workspaceName, style.seconds, Qt.vector4d(c[0],c[1],c[2],c[3]), style.vertical)
  }

  property bool awaitingSwap: false
  property real askedAt: 0
  Connections {
    target: win.shell
    function onWindowClosed(addr) { if (win.field) win.field.closed(addr) }
    function onLayoutChanged() { win.collect() }
    function onStyleChanged() { win.collect() }
    function onConfigChanged() { if (win.field) win.field.configure(win.shell.config); win.collect() }
    function onFocusRectChanged() { Qt.callLater(win.collect) }
    function onNowChanged() {
      if (!win.field || !win.visible || win.awaitingSwap && win.shell.now-win.askedAt < 0.25) return
      win.awaitingSwap = true
      win.askedAt = win.shell.now
      win.field.advance(win.shell.now, Qt.vector4d(win.shell.pointerX-win.originX,
                    win.shell.pointerY-win.originY, win.shell.pointerVX, win.shell.pointerVY))
    }
  }
  Connections {
    target: loader.Window.window
    function onFrameSwapped() { win.awaitingSwap = false }
  }
  // Resolve the plugin on disk, outside Quickshell's virtual qs: URL scheme.
  readonly property var field: loader.item
  Connections {
    target: win.field
    function onFailed() { win.shell.failed() }
  }
  Loader {
    id: loader
    source: win.shell.fieldUrl
    onStatusChanged: if (status === Loader.Error) win.shell.failed()
    onLoaded: { win.field.configure(win.shell.config); win.collect() }
    anchors.fill: parent
    clip: true
  }
  ShaderEffect {
    anchors.fill: parent
    visible: win.shell.frost > 0.004
    blending: true
    fragmentShader: Qt.resolvedUrl("shaders/frost.frag.qsb")
    property size res: Qt.size(width, height)
    property real amount: win.shell.frost
    property real time: visible ? Math.floor(win.shell.now * 2) * 0.5 % 600 : 0
    layer.enabled: visible
    layer.smooth: true
    layer.textureSize: Qt.size(Math.ceil(width * 0.75), Math.ceil(height * 0.75))
  }
}
