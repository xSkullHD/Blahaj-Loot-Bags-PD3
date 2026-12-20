# Blahaj Loot Bags (PAYDAY 3)

Replaces the PAYDAY 3 loot duffel bags with a Blahaj shark plush. Every bag type can have its own finish, plush color and eyes.

**Mod page:** https://modworkshop.net/mod/60410 · **Author:** xSkullHD · **Requires:** PDML (PAYDAY 3 Mod Loader) EA_0.1.3

This repository is the full, editable source. Players don't need it. Download the mod from the mod page instead.

---

## Two editions

Blahaj Loot Bags comes in two editions. Both use the same shark model, materials and finishes. The difference is **how players choose the look**.

| | **Settings Page Edition** (1.5.0, current) | **Live Customizer Edition** (1.4.0, legacy) |
|---|---|---|
| Where you change looks | PAYDAY 3 **Settings → Mods → Blahaj** (PDML's built-in settings page) | Its own **Blahaj Customizer** window (F6) |
| Finishes | 14 (incl. Kawaii and Celeste) | 14 (incl. Kawaii and Celeste) |
| Eyes (None / Heart / Starry) | Per bag | Per bag |
| Plush color | Bag Default, 16 named presets, or Custom Color | 16 swatches plus hex entry |
| Custom colors | PDML color picker with hex box and paste button | Hex entry, plus save colors to named swatches |
| Live 3D preview | No. Changes show on the bags in game | Yes, a rotating preview in the window |
| When changes apply | Within a quarter second | Instantly |
| Menu styling | Matches the game's settings menu | Own UI with accent color and window sizes |
| Where looks are saved | PDML settings | The mod's own save file |
| What it adds to the mod | 1 data asset (`DA_Blahaj` rows) + 1 small Blueprint (`BP_Blahaj`) | Data asset, 2 Blueprints, a UI widget, a preview stage, icons and thumbnails |
| Editing it yourself | Easy. Add or edit rows in `DA_Blahaj`, and one Blueprint graph | Advanced. Large generated widget graphs |
| Distributed on ModWorkshop | **Yes** | No (source and GitHub release only) |

**Which one should I use?** The **Settings Page Edition** is the supported version and the one on ModWorkshop. The **Live Customizer Edition** is kept here for reference and for people who prefer the preview window. Looks saved in one edition don't carry over to the other.

---

## Installing (players)

1. Install **PDML** first.
2. Extract the mod zip and copy the **Blahaj** folder into the game's `Mods` folder:
   `...\PAYDAY3\PAYDAY3\Mods\Blahaj\Blahaj.uplugin`
3. Launch the game. *Blahaj Loot Bags* appears in the Mod Manager.
4. Choose looks under **Settings → Mods → Blahaj**.

Keep the `.pak`, `.utoc` and `.ucas` files inside the Blahaj folder. Don't move them to `~mods`.

**Update:** delete the old Blahaj folder, then install the new one. **Uninstall:** delete the Blahaj folder.

---

## Repository layout

| Path | Contents |
|---|---|
| `Mods/Blahaj/` | The mod plugin, Settings Page Edition (1.5.0): `Blahaj.uplugin`, icon, config, `DA_Blahaj`, `BP_Blahaj`, `PAL_Blahaj`, the 8 bag finish materials, `MPC_BlahajLootDetail` and the pattern textures. |
| `Content/` | Game asset overrides at their original paths: the money bag meshes (carried, dropped, secured, first person) and the 8 bag material instances. Shared by both editions. |
| `Editions/Live-Customizer-1.4/` | Only the files that differ in the Live Customizer Edition (its Blueprints, UI, data asset, package list and 1.4.0 plugin file). See its README. |
| `docs/Settings-Page-Guide.txt` | A beginner-friendly guide: where the files are, editing the settings page, how `BP_Blahaj` works node by node, and adding a new option. |
| `Tools/Blahaj-Settings/` | Editor tool that builds the Settings Page Edition (`BP_Blahaj` and the `DA_Blahaj` rows). |
| `Tools/Blahaj-Customizer/` | Editor tool that builds the Live Customizer Edition and the finish materials. |
| `Tools/Clean-Blahaj-Modkit.ps1` | Removes leftover temp files, autosaves and old build output from a PD3 modkit. |

The tools are editor-only. Nothing in `Tools/` ships with the mod.

---

## Building from source

**Requirements:** the PD3-Modkit with CrimeFactory and the UE5-PD3 editor, and PDML installed in the modkit.

1. Copy `Mods/Blahaj` into the modkit's `Mods` folder.
2. Copy everything under `Content/` into the modkit's `Content` folder, keeping the folder paths.
3. Open `PAYDAY3.uproject`.
4. Open **CrimeFactory**, tick **Blahaj Loot Bags**, and click **Forge Selected!**

To build the **Live Customizer Edition** instead, do steps 1–2, copy `Editions/Live-Customizer-1.4/Mods/Blahaj` over the modkit's `Mods/Blahaj` (replace files), then continue with step 3.

### Finding the mod in the editor
The mod is a plugin. In the Content Browser, open **Settings → Show Plugin Content**, then go to **Plugins → Blahaj**. (`Content > Mods > Blahaj` is not the mod.)

---

## How the Settings Page Edition works

- **`DA_Blahaj`** (PDML mod metadata) lists one settings group per bag type. Each group has four rows: Finish, Plush Color, Custom Color and Eyes. PDML draws the settings page from these rows. No UI code is needed.
- **`BP_Blahaj`** is a PDML mod actor. Four times a second it reads each bag's four settings and writes them to **`MPC_BlahajLootDetail`**.
- The **finish materials** read that parameter collection, so every bag of that type updates at once.

The full walkthrough, including every node in `BP_Blahaj`, is in [`docs/Settings-Page-Guide.txt`](docs/Settings-Page-Guide.txt).

---

## Credits

- Original shark model: [hughesy](https://hughesy.booth.pm)
- Original Blahaj mod: [modworkshop.net/mod/44016](https://modworkshop.net/mod/44016)
- Kawaii pattern based on the Call of Duty: Black Ops II camo
- Celeste pattern generated by `Tools/Blahaj-Customizer/Patterns/make_celeste.py`

Dedicated to meowmories <3
