import QtQuick
import Quickshell.Io
import qs.Commons as Commons
import qs.Ui as Ui

Ui.BarWidget {
  id: root
  moduleName: "io.github.parkerrdev.christmas"
  implicitWidth: vertical ? barSize : button.implicitWidth
  implicitHeight: vertical ? button.implicitHeight : barSize
  property bool expanded: false
  property bool unavailable: false
  readonly property var host: bar
  readonly property var controller: host?.shell?.serviceFor?.(moduleName) ?? null
  readonly property bool busy: controller?.busy ?? fallback.running
  readonly property string current: unavailable || controller?.failed ? "error" : controller?.mode ?? choice.mode

  function close() { expanded = false }

  function choose(mode) {
    if (busy) return
    unavailable = false
    if (controller) controller.select(mode)
    else {
      fallback.command = ["omarchy-shell", root.moduleName, "set", mode]
      fallback.running = true
    }
    close()
  }

  Choice { id: choice }
  Process {
    id: fallback
    stdout: StdioCollector { id: response; waitForEnd: true }
    onExited: function(code) {
      root.unavailable = code !== 0 || response.text.trim() !== "ok"
      if (root.unavailable) root.expanded = true
      choice.refresh()
    }
  }
  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  Ui.BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: root.busy ? "󰔟" : root.current === "error" ? "󰼩"
        : root.current === "off" ? "󱓣" : root.current === "christmas" ? "󰐅" : "󰜗"
    tooltipText: "Christmas Mode · " + strings.t(root.busy ? "busy" : root.current).replace(/[<>]/g, "")
    Accessible.name: tooltipText
    Accessible.role: Accessible.Button
    onPressed: function(mouseButton) {
      choice.refresh()
      if (mouseButton === Qt.RightButton) root.choose(root.current === "off" ? "snow" : "off")
      else if (mouseButton === Qt.LeftButton) root.expanded = !root.expanded
    }
  }

  Ui.PopupCard {
    id: popup
    anchorItem: root
    bar: root.bar
    owner: root
    open: root.expanded
    contentWidth: fittedContentWidth(Math.max(Commons.Style.space(180), snow.contentWidth,
                  christmas.contentWidth, off.contentWidth) + padding * 2 + Commons.Style.space(6))
    contentHeight: fittedContentHeight(menu.implicitHeight)
    Column {
      id: menu
      width: parent.width
      enabled: !root.busy
      Ui.PopupMenuRow {
        id: snow
        text: strings.t("snow")
        checked: root.current === "snow"
        onTriggered: root.choose("snow")
      }
      Ui.PopupMenuRow {
        id: christmas
        text: strings.t("christmas")
        checked: root.current === "christmas"
        onTriggered: root.choose("christmas")
      }
      Ui.PopupMenuRow {
        id: off
        text: strings.t("off")
        checked: root.current === "off"
        onTriggered: root.choose("off")
      }
    }
  }
}
