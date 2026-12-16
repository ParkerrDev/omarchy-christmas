pragma ComponentBehavior: Bound
import QtQuick

// A compiler-free field for machines without the matching Qt development files.
// The host clock already stops for fullscreen applications and the lock screen.
Item {
  id: field
  signal failed()
  property real time: 0
  property real density: 0.5
  property real speed: 1
  property real drift: 0.3
  property real size: 1
  function configure(config) {
    density = Math.max(0, Math.min(1.5, config.density))
    speed = Math.max(0.1, Math.min(4, config.fallSpeed))
    size = Math.max(0.25, Math.min(3, config.flakeSize))
    drift = Math.max(-2, Math.min(2, config.wind * config.windDirection))
  }
  function sync(windows, workspace, seconds, curve, vertical) {}
  function closed(address) {}
  function advance(now, pointer) { time = now }

  Repeater {
    model: Math.min(240, Math.round(field.width * field.height * 0.00015 * field.density))
    Rectangle {
      required property int index
      readonly property real depth: 0.25 + 0.75 * ((index * 0.754877666) % 1)
      readonly property real run: field.time * depth
      readonly property real span: field.width + 24
      readonly property real offset: index * 0.618034 * span + 42 * run * field.drift
      width: field.size * (1 + 3 * depth)
      height: width
      radius: width / 2
      color: "#f1f7ff"
      opacity: depth * 0.86
      x: ((offset % span + span) % span) - 12 + 6 * Math.sin(run + index)
      y: (index * 127.53 + 96 * field.speed * run) % (field.height + 16) - 8
    }
  }
}
