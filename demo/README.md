# Recording Christmas Mode

[Play the demo](christmas.mp4). This is a silent, real-time capture at 1600 × 1000 and 30 fps. The bar is at the top. The demo uses larger flakes and faster accumulation so you can see the window shed snow in a short clip.

```json
{"density":0.85,"pileSpeed":14,"windowPileMax":24,"groundPileMax":26,"flakeSize":1.4}
```

Use a spare desktop. Choose **Christmas theme + snow** and the first background. Run `python3 demo/card.py` in a floating foot terminal with JetBrainsMono Nerd Font at 24 pt and opacity 0.96. Use `python3 demo/card.py theme` for the theme screenshot. Place the 526 × 536 window at (875, 240) and wait for the snow to settle.

1. Record the settled window for 2.6 seconds.
2. Open the bar menu. Hover over the selected Christmas option, then click it to close the menu.
3. At 5.7 seconds, run `python3 demo/move.py` from outside the recording workspace. It moves the focused window on the recording compositor left and back with two cosine curves. Keep the card focused.
4. At 10 seconds, press Return to close the card. Hold on the falling snow for two seconds.

Capture with wf-recorder and export with FFmpeg.

```sh
wf-recorder -D -r 30 -c libx264 -p preset=ultrafast -p crf=16 -x yuv420p -f movie.mkv
ffmpeg -i movie.mkv -an -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart christmas.mp4
```

[Background credits](../theme/CREDITS.md)
