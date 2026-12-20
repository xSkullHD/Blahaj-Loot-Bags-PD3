# Blahaj-Settings tool (Settings Page Edition builder)

Builds the Settings Page Edition into a PD3 modkit:

- creates `BP_Blahaj` (the mod actor that applies the settings to the bags)
- fills `DA_Blahaj` with the per-bag settings rows
- removes the Live Customizer assets, if present
- tidies leftover import assets and old build output

Everything it makes can also be built or edited by hand. See [`docs/Settings-Page-Guide.txt`](../../docs/Settings-Page-Guide.txt).

## Run

Close the editor first, then from this folder:

```
powershell -NoProfile -ExecutionPolicy Bypass -File .\Apply-Blahaj-Settings.ps1
```

Options: `-Project` (default `T:\PD3-Modkit-main\PAYDAY3.uproject`), `-Editor`, `-Version`.

The script compiles the editor-only `BlahajAuthoring` plugin in a temporary host project and runs the editor headless with `apply_simple.py`. It backs up `Mods\Blahaj` first and restores the backup automatically if anything fails.

## Files

| File | Purpose |
|---|---|
| `Apply-Blahaj-Settings.ps1` | Builds the tool plugin, runs the update, handles backups |
| `apply_simple.py` | Editor script: deletes old assets, builds `BP_Blahaj`, writes the `DA_Blahaj` rows, cleans up |
| `bag_appearance.json` | Bag keys, labels and default plush colors |
| `BlahajAuthoring/` | Editor-only C++ plugin with the Blueprint and settings builders (`CreateSettingsHost`, `RegisterSimpleSettings`) |
