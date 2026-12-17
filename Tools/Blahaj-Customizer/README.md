# Blahaj 1.4.0 – Customizer update

Run this on top of 1.3.0. Your bag looks and saved swatches carry over. If Heart Eyes was on, every bag starts with Heart eyes.

## What changes
- **Eyes per bag.** Each bag has its own **None / Heart / Starry** choice, under the preview. Starry eyes are a soft gold star with a small white shine. Reset This Bag and Reset All also reset the eyes.
- **Settings (gear button next to Close):**
  - **Accent color.** Eight presets, or your own hex code. It colors the top bar, the selected items, the check buttons and the word "Customizer".
  - **Window size.** Small (70%), Medium (85%), Large (100%, the current size) or Custom. Moving the slider switches to Custom. The whole panel scales, so the layout stays the same at every size.
  - **Reset appearance.** Goes back to blue at Large.
  - Your settings are saved with the rest.
- **Bag list.**
  - The color dot now shows the bag's color, or a round preview of its pattern when a finish is chosen.
  - The dot updates on the first click. Before, the list read its colors before the new color was applied, so it always lagged one change behind.
  - The "1 BAG TYPE" heading is removed, along with the numbers on the other headings.
- **Hex colors no longer drift.** Typing or applying a color reads and writes it with the same sRGB conversion, so #D72336 stays #D72336.
  - The 16 built-in swatches now use this conversion too, so their colors shift very slightly.
  - Swatches you saved before this update may show a slightly different hex code when picked.
- **Swatch names** only appear while the mouse is over a swatch.
- **Other changes.**
  - The Apply button is now a check mark.
  - Bag Default is removed (Reset This Bag does the same job).
  - The swatch name box is wider and its placeholder reads "Swatch name".
  - The version number is no longer shown on screen.

## Run
Close the editor. Then run this in PowerShell from this folder:

```
powershell -NoProfile -ExecutionPolicy Bypass -File .\Apply-Blahaj-Customizer.ps1
```

It backs up `Mods\Blahaj` first and restores it automatically if anything fails.

## If something fails
Send the console output. All of the files below are in the backup folder that the script prints.
- If the compile step failed, also send `authoring-build.log`.
- If the generate step failed, also send `status.json` and `editor.log`.
