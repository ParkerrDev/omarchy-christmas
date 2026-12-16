# Christmas Mode

Snow settles on your windows and falls off when you move them. Keep your wallpaper or switch on the live fireplace.

[Watch the 12-second demo](https://raw.githubusercontent.com/ParkerrDev/omarchy-christmas/master/demo/christmas.mp4) · [See the theme and wallpaper](theme/)

[![Snow resting on a terminal beside the Christmas fireplace](preview.webp)](https://raw.githubusercontent.com/ParkerrDev/omarchy-christmas/master/demo/christmas.mp4)

<a name="install"></a>

```sh
omarchy plugin add https://github.com/ParkerrDev/omarchy-christmas.git --enable
```

Click the snowflake in the bar. The first time you start the snow, the plugin compiles its renderer locally. The hourglass disappears when it's ready. If the compiler or Qt headers are missing, a lighter QML renderer keeps the snow falling without window piles or pointer effects.

<details>
<summary><a name="snow-theme-and-fireplace"></a><b>Snow, theme and fireplace</b></summary>

| Choose | What happens |
| --- | --- |
| **Snow only** | Snow falls over your desktop. Move the pointer to stir it. |
| **Christmas theme + snow** | Start the snow and switch to the Christmas colors and live fireplace. |
| **Off** | Stop the snow. This is the default on a fresh install. |

Right-click to toggle snow on or turn the effect off. The shell remembers your last choice. Snow stays out of the bar, lets clicks through and hides on screens with a fullscreen app. After three idle minutes, frost starts to grow in the corners.

When you leave **Christmas theme + snow**, the plugin restores the previous theme if its own selection is still active. If Christmas was already active, the plugin brings back the wallpaper it replaced. A theme you pick yourself takes priority.

The plugin installs the [Christmas theme](theme/) in `~/.config/omarchy/themes/christmas/`. It adds the loop to an existing matching palette and leaves your files intact. If a different theme uses that name, **Snow only** still works.

The silent video and a matching still come with the plugin. Omarchy plays the video locally, with no downloads or extra wallpaper service. Use the background picker to switch to the still.

</details>

<details>
<summary><a name="settings"></a><b>Settings</b></summary>

Settings must be a regular file of at most 16 KiB. To change the snowfall, create `~/.config/omarchy-christmas/settings.json`. Save edits while snow is falling. If you create the folder for the first time, switch the snow off and back on.

```json
{
  "density": 0.8,
  "wind": 0.2,
  "pileSpeed": 4,
  "frost": false
}
```

<details>
<summary>All snow settings</summary>

| Setting | Default | What it does |
|---|---|---|
| `density` | 0.5 | How much snow falls, 0 to 1.5. |
| `flakeSize` | 1.0 | Size of every flake, about 0.6 to 1.6. |
| `fallSpeed` | 1.0 | How fast flakes fall, 0.5 to 2. |
| `wind` | 0.3 | Wind strength, 0 (still air) to 1 (stormy). Gusts come and go on their own. |
| `windDirection` | 1 | 1 blows to the right, -1 to the left. |
| `behindWindows` | true | The far layer of small flakes, seen only between windows. |
| `crystals` | true | Larger, six-armed crystals. |
| `nearFlakes` | true | Sparse big soft flakes close to the eye. |
| `piles` | true | Snow lies on window tops and along the bottom of the screen. |
| `pileSpeed` | 1.0 | Mass deposited per landing, as a multiplier from 0 to 25. |
| `windowPileMax` | 14 | Deepest snow on a window, in px. Snow never grows into the window or bar above. |
| `groundPileMax` | 14 | Deepest snow along the bottom of the screen, in px. |
| `landOnWindows` | 0.35 | Share of falling flakes that land on window tops. The rest fall past to the ground. |
| `dropOnMove` | true | Allow snow to slide and fall when a window accelerates, shrinks or closes. |
| `cursor` | true | The pointer pushes flakes aside. |
| `cursorStrength` | 0.6 | How strongly, 0 to 1. |
| `frost` | true | Frost creeps in from the corners while you are idle. |
| `frostAfter` | 180 | Seconds idle before the frost starts (10 at least). Idle inhibitors, such as a playing video, hold it off. |
| `frostStrength` | 0.6 | How far and how thick the frost grows, 0 to 1. |
| `fps` | 30 | Frame rate cap. Higher rates use more power. |
| `idleFps` | 20 | Frame rate while you are idle. |
| `screens` | [] | Output names to snow on, such as `["eDP-2"]`. Empty means every output except headless ones. |
| `headless` | false | Also snow on headless (virtual) outputs when `screens` is empty. |

</details>

For a key binding or script, send one command at a time. A reply of `ok` means the shell accepted the request. Check `status` for the active mode, `busy` or `error`.

```sh
omarchy-shell io.github.parkerrdev.christmas set snow
omarchy-shell io.github.parkerrdev.christmas set christmas
omarchy-shell io.github.parkerrdev.christmas set off
omarchy-shell io.github.parkerrdev.christmas status
```

</details>

<details>
<summary><a name="dependencies"></a><b>Dependencies</b></summary>

Tested on Omarchy 4.6 with Hyprland, Omarchy Shell, Quickshell and hardware-accelerated Qt Quick. The full renderer builds from the included C++20 source. It needs GCC, pkgconf, qt6-base and qt6-declarative (Qt 6.10 or newer). The plugin also uses Python 3, Bash, coreutils, util-linux and libnotify. Omarchy handles video playback through OWE.

The service runs in the shell process. It reads pointer position, window geometry and workspace changes from Hyprland. It estimates positions during workspace animations, so the snow can trail moving windows briefly. Each output tracks up to 24 active windows and 12 departing windows, with 16 MiB for snow bank textures. Up to 96 window banks are cached across outputs. Everything runs locally.

If the hourglass turns into a warning, run `bash ~/.config/omarchy/plugins/io.github.parkerrdev.christmas/snow/build` in a terminal to see compiler errors. If only the Christmas theme fails, check the theme folder for a name conflict.

</details>

<details>
<summary><a name="remove"></a><b>Remove</b></summary>

Choose **Off** first so the plugin can restore your theme. Then run

```sh
omarchy plugin disable io.github.parkerrdev.christmas
omarchy plugin remove io.github.parkerrdev.christmas
```

Christmas stays in the theme picker. If the plugin created the theme and you want to delete it, switch to another theme and run `omarchy theme remove christmas`. This deletes the whole theme folder, including any edits. The optional settings, cached build in `$XDG_CACHE_HOME/omarchy-christmas` (normally `~/.cache/omarchy-christmas`) and choice in `~/.local/state/omarchy/christmas-mode.json` stay on disk.

</details>

<details>
<summary><a name="development"></a><b>Development</b></summary>

Run `tests/check` on Omarchy to validate the plugin, build the renderer and check mode switching, window physics, rendering and translations. After editing the frost shader, run `snow/shaders/build` with qt6-shadertools installed. The [demo files](demo/) include the terminal card and window movement.

[MIT license](LICENSE). See [snow credits](snow/NOTICE) for the MIT-licensed work from omarchy-flurry and Frostline, and [artwork credits](theme/CREDITS.md) for the fireplace video and still.

</details>
