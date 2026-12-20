"""Blahaj 1.5.0: replace the Customizer menu with per-bag rows on PDML's own settings page.

Run through Apply-Blahaj-Settings.ps1. The finish materials, patterns and per-bag eyes from 1.4 stay as they are.
"""
import json
import os
import traceback
from pathlib import Path

import unreal as ue

HERE = Path(__file__).resolve().parent
STATUS = Path(os.environ["BLAHAJ_CUSTOMIZER_STATUS"])
EDIT = ue.EditorAssetLibrary
LIB = ue.BlahajAuthoringLibrary

ROOT = "/Blahaj"
UI = ROOT + "/UI"
MPC = ROOT + "/Materials/MPC_BlahajLootDetail"
HOST = ROOT + "/BP_Blahaj"
REMOVED = [HOST, ROOT + "/BP_BlahajSave", ROOT + "/BP_BlahajLootDetail"]
# Old import folder in the game content. Only assets nothing else uses get deleted.
LEFTOVER = "/Game/Mods/Blahaj"

BAGS = json.loads((HERE / "bag_appearance.json").read_text(encoding="utf-8"))
FINISHES = ["Original Plush", "Army Camo", "Blue Woodland", "Digital Army", "Arctic Digital", "Red Tiger",
            "Blue Tiger", "Spectrum", "Blunt Force", "1987", "Damascus", "Oceanic", "Kawaii", "Celeste"]
PRESETS = [
    ("Blahaj Blue", "3C8DDB"), ("Ocean", "1F5FAF"), ("Sky", "7EC8F2"), ("Teal", "1FA79B"),
    ("Mint", "7FE0B5"), ("Lime", "8DD43A"), ("Sunshine", "FFD23F"), ("Tangerine", "FF8A2B"),
    ("Coral", "FF6B5E"), ("Crimson", "D62839"), ("Hot Pink", "FF4FA3"), ("Bubblegum", "FFA6D2"),
    ("Lavender", "B79CFF"), ("Royal Purple", "6A3FC9"), ("Graphite", "4A4E57"), ("Snow", "F2F4F7"),
]

log_lines = []


def note(message):
    log_lines.append(message)
    ue.log("[BlahajSettings] " + message)


def need(ok, message):
    if not ok:
        raise RuntimeError(message)


def load(package, cls=None):
    asset = ue.load_asset(f"{package}.{package.rsplit('/', 1)[-1]}")
    need(asset is not None and (cls is None or isinstance(asset, cls)), f"Could not load {package}")
    return asset


def unpack(result, what):
    value, error = result if isinstance(result, tuple) else (result, "")
    need(value is not None and not error, f"{what} failed:\n{error}")
    return value


def plush_tint(hex_code):
    """Plush tints are 2x the linear color (exact sRGB curve), the same scale the materials expect."""
    def channel(pair):
        c = int(pair, 16) / 255.0
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return ue.LinearColor(*(2.0 * channel(hex_code[i:i + 2]) for i in (0, 2, 4)), 1.0)


def run():
    registry = ue.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    meta = load(ROOT + "/DA_Blahaj")
    pal = load(ROOT + "/PAL_Blahaj", ue.PrimaryAssetLabel)
    collection = load(MPC, ue.MaterialParameterCollection)
    keys = [bag["key"] for bag in BAGS]
    labels = [bag["label"] for bag in BAGS]
    defaults = [ue.LinearColor(*bag["tint"], 1.0) for bag in BAGS]

    # 1. Stop shipping the Customizer: drop it from the PAL, then delete it.
    explicit = [a for a in pal.get_editor_property("explicit_assets")
                if a and not a.get_path_name().startswith(UI + "/")
                and a.get_path_name().split(".", 1)[0] not in REMOVED]
    pal.set_editor_property("explicit_assets", explicit)
    for package in REMOVED:
        if EDIT.does_asset_exist(package):
            need(EDIT.delete_asset(package), f"Could not delete {package}")
            note(f"Removed {package}")
    if EDIT.does_directory_exist(UI):
        need(EDIT.delete_directory(UI), f"Could not delete {UI}")
        note("Removed the Customizer menu, preview, thumbnails and icons")

    # 2. New Mod Actor that applies the settings page to the materials.
    host = unpack(LIB.create_settings_host(collection, keys, defaults, [plush_tint(c) for _, c in PRESETS]),
                  "Settings host")
    note("Built BP_Blahaj (applies the settings page to the bags)")

    # 3. PDML settings page: Finish / Plush Color / Custom Color / Eyes for every bag.
    # Custom Color starts at each bag's own default (PDML stores plain colors; the tint scale is 2x).
    custom_defaults = [ue.LinearColor(c.r / 2.0, c.g / 2.0, c.b / 2.0, 1.0) for c in defaults]
    error = LIB.register_simple_settings(meta, host, keys, labels, FINISHES, [name for name, _ in PRESETS],
                                         custom_defaults)
    need(not error, error)
    note(f"PDML settings page now has Finish, Plush Color, Custom Color and Eyes for {len(keys)} bags")

    # 4. Ship the new actor.
    blueprint = load(HOST, ue.Blueprint)
    if blueprint.get_path_name() not in {a.get_path_name() for a in explicit}:
        explicit.append(blueprint)
    pal.set_editor_property("explicit_assets", explicit)
    for asset in (blueprint, meta, pal):
        need(EDIT.save_loaded_asset(asset, False), f"Could not save {asset.get_path_name()}")

    # 5. Tidy up the old import folder in the game content.
    clean_leftovers()
    return {"success": True, "log": log_lines}



def clean_leftovers():
    """Delete assets in /Game/Mods/Blahaj that nothing outside the deleted set uses."""
    if not EDIT.does_directory_exist(LEFTOVER):
        return
    registry = ue.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    options = ue.AssetRegistryDependencyOptions(include_soft_package_references=True,
                                                include_hard_package_references=True,
                                                include_searchable_names=False,
                                                include_soft_management_references=False,
                                                include_hard_management_references=False)
    packages = {path.split(".", 1)[0] for path in EDIT.list_assets(LEFTOVER, recursive=True, include_folder=False)}
    unused = set(packages)
    users = {}
    changed = True
    while changed:
        changed = False
        for package in sorted(unused):
            outside = [str(r) for r in (registry.get_referencers(package, options) or [])
                       if str(r) != package and str(r) not in unused]
            if outside:
                unused.discard(package)
                users[package] = outside
                changed = True
    for package in sorted(unused):
        if EDIT.delete_asset(package):
            note(f"Cleanup: removed unused {package}")
        else:
            note(f"Cleanup: could not remove {package} (left as is)")
    for package, outside in sorted(users.items()):
        note(f"Cleanup: kept {package} (used by {outside[0]})")
    if not users:
        EDIT.delete_directory(LEFTOVER)
        note(f"Cleanup: removed the empty {LEFTOVER} folder")


try:
    result = run()
except Exception:
    STATUS.write_text(json.dumps({"success": False, "error": traceback.format_exc(), "log": log_lines},
                                 indent=2), encoding="utf-8")
    ue.log_error(traceback.format_exc())
    raise
else:
    STATUS.write_text(json.dumps(result, indent=2), encoding="utf-8")
