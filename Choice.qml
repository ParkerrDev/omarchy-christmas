import QtQuick
import Quickshell
import qs.Commons as Commons

// A replacement bar may not expose the service. Each bar can still
// observe the same committed choice and send commands over shell IPC.
QtObject {
  id: choice
  readonly property string stateHome: Quickshell.env("HOME") + "/.local/state/"
  readonly property Commons.WatchedFile saved: Commons.WatchedFile {
    path: choice.stateHome + "omarchy/christmas-mode.json"
  }
  readonly property Commons.WatchedFile theme: Commons.WatchedFile {
    path: choice.stateHome + "omarchy/current/theme.name"
  }
  readonly property string mode: {
    try {
      const value = JSON.parse(saved.text || "{}").mode
      if (value === "christmas" && theme.text.trim() === "christmas-hearth") return value
      return value === "christmas" || value === "snow" ? "snow" : "off"
    } catch (error) {
      console.warn("Christmas Mode: invalid mode file")
      return "off"
    }
  }
  function refresh() {
    saved.reread()
    theme.reread()
  }
}
