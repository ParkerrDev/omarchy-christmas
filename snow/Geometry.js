// Coordinates are logical client pixels. Neither a border nor the glass
// outline, shadow or resize hit area is a physical surface.
function topInset(client, style) {
    if (!style.height || !client.floating || client.fullscreen) return 0
    var tags = client.tags || []
    function tagged(name) { return tags.includes(name) || tags.includes(name + "*") }
    if (style.tag && !tagged(style.tag)) return 0
    var app = client.class || ""
    if (tagged("pip") || /^WebcamOverlay-(small|medium|large)$/.test(app)
        || (app === "Hermes" && client.title === "Hermes HUD")) return 0
    // Omarchy leaves Chromium's client-side frame intact. Web apps have
    // their own class and get a server titlebar like other floating apps.
    if (/^((google-)?chrom(e|ium)|brave-(browser|origin)|microsoft-edge|vivaldi-stable|helium)$/i.test(app)) return 0
    return style.height
}

function style(text) {
    var parts = text.trim().split(/\n\s*\n\s*\n/)
    function read(i) { try { return JSON.parse(parts[i]) } catch (e) { return {} } }
    var anim = read(5), leaf = {}, curve = [0.05,0.9,0.1,1]
    for (var a of anim[0] || []) if (a.name === "workspaces") leaf = a
    for (var c of anim[1] || []) if (c.name === leaf.bezier) curve = [c.X0,c.Y0,c.X1,c.Y1]
    var slide = read(4).bool && leaf.enabled && /^slide/.test(leaf.style || "")
    return { power: read(6).float || 2, height: read(0).bool ? Math.max(0, read(3).int || 0) : 0,
             tag: read(1).str || "", rounding: Math.max(0, read(2).int || 0) * (read(6).float || 2) / 2,
             seconds: slide ? leaf.speed * 0.1 : 0, vertical: /vert/.test(leaf.style || ""), curve: curve }
}

function sameWorkspace(current, candidate) {
    if (!current || !candidate || !current.name) return false
    return current.name === candidate.name
}
