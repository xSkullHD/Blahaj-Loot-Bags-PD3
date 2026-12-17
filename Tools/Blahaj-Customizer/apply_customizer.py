"""Build the Blahaj Customizer (1.4.0) inside the PD3 modkit. Run through Apply-Blahaj-Customizer.ps1."""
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
MATERIALS = ROOT + "/Materials"
MPC = MATERIALS + "/MPC_BlahajLootDetail"
FABRIC = MATERIALS + "/T_MoneyBag_01_BR"
COMPONENTS = "/Game/Gameplay/Player/Props/Moneybag_01/Component/"
SECURED_MESH = "/Game/Gameplay/Player/Props/Moneybag_01/Meshes/MoneyBag_01_PD3"
RENDER_TARGET = UI + "/RT_BlahajPreview"
OLD_ACTOR = ROOT + "/BP_BlahajLootDetail"
GENERATED = [ROOT + "/BP_Blahaj", UI + "/WBP_BlahajCustomizer", UI + "/BP_BlahajPreviewStage", ROOT + "/BP_BlahajSave"]

BAGS = json.loads((HERE / "bag_appearance.json").read_text(encoding="utf-8"))
FINISHES = ["Original Plush", "Army Camo", "Blue Woodland", "Digital Army", "Arctic Digital", "Red Tiger",
            "Blue Tiger", "Spectrum", "Blunt Force", "1987", "Damascus", "Oceanic", "Kawaii", "Celeste"]
PATTERNS = ["Kawaii", "Celeste"]   # new printed finishes in slots 12 and 13 (replacing Chrome and Gold)
SWATCHES = [
    ("Blahaj Blue", "3C8DDB"), ("Ocean", "1F5FAF"), ("Sky", "7EC8F2"), ("Teal", "1FA79B"),
    ("Mint", "7FE0B5"), ("Lime", "8DD43A"), ("Sunshine", "FFD23F"), ("Tangerine", "FF8A2B"),
    ("Coral", "FF6B5E"), ("Crimson", "D62839"), ("Hot Pink", "FF4FA3"), ("Bubblegum", "FFA6D2"),
    ("Lavender", "B79CFF"), ("Royal Purple", "6A3FC9"), ("Graphite", "4A4E57"), ("Snow", "F2F4F7"),
]

log_lines = []


def note(message):
    log_lines.append(message)
    ue.log("[BlahajCustomizer] " + message)


def need(ok, message):
    if not ok:
        raise RuntimeError(message)


def load(package, cls=None):
    asset = ue.load_asset(f"{package}.{package.rsplit('/', 1)[-1]}")
    need(asset is not None and (cls is None or isinstance(asset, cls)), f"Could not load {package}")
    return asset


def unpack(result, what):
    """C++ functions with an FString& Error out-param return (value, error)."""
    if isinstance(result, tuple):
        value, error = result
    else:
        value, error = result, ""
    need(value is not None and not error, f"{what} failed:\n{error}")
    return value


def srgb_channel(hex_pair):
    # Exact sRGB curve (the same one the hex box and the hex readout use, so colors round-trip).
    c = int(hex_pair, 16) / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def swatch(hex_code):
    linear = [srgb_channel(hex_code[i:i + 2]) for i in (0, 2, 4)]
    tint = ue.LinearColor(*(2.0 * c for c in linear), 1.0)       # same mapping as the hex box
    display = ue.LinearColor(*linear, 1.0)
    return tint, display


def import_ui_textures(folder, names, destination, mips=False):
    tasks = []
    for name in names:
        task = ue.AssetImportTask()
        task.set_editor_property("filename", str(HERE / folder / f"{name}.png"))
        task.set_editor_property("destination_path", destination)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        tasks.append(task)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    textures = []
    for name in names:
        texture = load(f"{destination}/{name}", ue.Texture2D)
        texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_EDITOR_ICON)
        texture.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_UI)
        # Small icons are drawn far below their source size; mips keep them smooth.
        texture.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE if mips
                                    else ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("srgb", True)
        textures.append(texture)
    return textures


def import_patterns():
    tasks = []
    for name in PATTERNS:
        task = ue.AssetImportTask()
        task.set_editor_property("filename", str(HERE / "Patterns" / f"T_Blahaj_{name}.png"))
        task.set_editor_property("destination_path", MATERIALS)
        task.set_editor_property("destination_name", f"T_Blahaj_{name}")
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        tasks.append(task)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    textures = []
    for name in PATTERNS:
        texture = load(f"{MATERIALS}/T_Blahaj_{name}", ue.Texture2D)
        texture.set_editor_property("srgb", True)
        texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_DEFAULT)
        texture.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_WORLD)
        texture.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
        textures.append(texture)
    return textures


def render_target():
    if EDIT.does_asset_exist(RENDER_TARGET):
        target = load(RENDER_TARGET, ue.TextureRenderTarget2D)
    else:
        target = ue.AssetToolsHelpers.get_asset_tools().create_asset(
            "RT_BlahajPreview", UI, ue.TextureRenderTarget2D, ue.TextureRenderTargetFactoryNew())
        need(isinstance(target, ue.TextureRenderTarget2D), "Could not create the preview render target.")
    target.set_editor_property("size_x", 640)
    target.set_editor_property("size_y", 640)
    target.set_editor_property("render_target_format", ue.TextureRenderTargetFormat.RTF_RGBA8)
    target.set_editor_property("clear_color", ue.LinearColor(0.0, 0.0, 0.0, 1.0))
    return target


def remove_generated():
    for package in GENERATED:
        if EDIT.does_asset_exist(package):
            need(EDIT.delete_asset(package), f"Could not remove the previous {package}")
            note(f"Replaced previous {package}")


def run():
    registry = ue.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    meta = load(ROOT + "/DA_Blahaj")
    pal = load(ROOT + "/PAL_Blahaj", ue.PrimaryAssetLabel)
    collection = load(MPC, ue.MaterialParameterCollection)
    fabric = load(FABRIC, ue.Texture2D)
    keys = [bag["key"] for bag in BAGS]
    labels = [bag["label"] for bag in BAGS]
    defaults = [ue.LinearColor(*bag["tint"], 1.0) for bag in BAGS]
    instances = [load(COMPONENTS + bag["instance"], ue.MaterialInstanceConstant) for bag in BAGS]

    # 1. Materials: Kawaii and Celeste prints; per-bag eyes (none / heart / starry).
    error = LIB.ensure_collection_scalars(collection, [key + "Eyes" for key in keys])
    need(not error, error)
    patterns = import_patterns()
    materials = [load(f"{MATERIALS}/M_BlahajDetailFinish_{key}", ue.Material) for key in keys]
    for key, material in zip(keys, materials):
        error = LIB.upgrade_finish_material(material, fabric, *patterns, key)
        need(not error, error)
    note(f"Added per-bag eye settings and upgraded {len(materials)} finish materials")

    # 2. Generated Blueprints (rebuilt from scratch on every run).
    remove_generated()
    thumbnails = import_ui_textures("Thumbs", [f"T_BlahajThumb_{i:02d}" for i in range(len(FINISHES))], UI + "/Thumbs")
    chips = import_ui_textures("Icons", [f"T_BlahajChip_{i:02d}" for i in range(len(FINISHES))], UI + "/Icons", True)
    icons = import_ui_textures("Icons", [f"T_BlahajIcon_{n}" for n in ("Check", "Gear", "Heart", "Star")], UI + "/Icons", True)
    target = render_target()
    stage = unpack(LIB.create_preview_stage(load(SECURED_MESH, ue.StaticMesh), target), "Preview stage")
    save_class = unpack(LIB.create_customizer_save(keys, len(SWATCHES)), "Save class")
    tints, displays = zip(*(swatch(code) for _, code in SWATCHES))
    widget = unpack(LIB.create_customizer_widget(
        save_class, stage, collection, target, thumbnails, chips, icons, FINISHES, keys, labels, defaults,
        instances, list(tints), list(displays), [name for name, _ in SWATCHES]), "Customizer widget")
    host = unpack(LIB.create_customizer_host(widget, save_class, collection, keys), "Host actor")
    note("Built BP_Blahaj, WBP_BlahajCustomizer, BP_BlahajPreviewStage and BP_BlahajSave")

    # 3. PDML page: one keybind row, new Mod Actor.
    error = LIB.register_customizer_settings(meta, host)
    need(not error, error)
    note("PDML page now shows the Open Blahaj Customizer key (default F6)")

    # 4. PAL: ship the new assets, drop the old actor.
    blueprints = [load(package, ue.Blueprint) for package in GENERATED]
    wanted = [*blueprints, target, *thumbnails, *chips, *icons, *patterns, collection, *materials]
    explicit = [a for a in pal.get_editor_property("explicit_assets")
                if a and a.get_path_name().split(".", 1)[0] != OLD_ACTOR]
    paths = {a.get_path_name() for a in explicit}
    for asset in wanted:
        if asset.get_path_name() not in paths:
            explicit.append(asset)
            paths.add(asset.get_path_name())
    pal.set_editor_property("explicit_assets", explicit)

    for asset in (collection, *patterns, *materials, *thumbnails, *chips, *icons, target, *blueprints, meta, pal):
        need(EDIT.save_loaded_asset(asset, False), f"Could not save {asset.get_path_name()}")

    # 5. Retire the old polling actor once nothing references it.
    registry.search_all_assets(True)
    if EDIT.does_asset_exist(OLD_ACTOR):
        refs = [str(r) for r in (EDIT.find_package_referencers_for_asset(OLD_ACTOR, False) or [])]
        outside = [r for r in refs if r not in (ROOT + "/PAL_Blahaj", ROOT + "/DA_Blahaj")]
        if outside:
            note(f"Kept {OLD_ACTOR}; still referenced by {outside}")
        else:
            need(EDIT.delete_asset(OLD_ACTOR), f"Could not delete {OLD_ACTOR}")
            note("Removed the old BP_BlahajLootDetail")
    return {"success": True, "log": log_lines}


try:
    result = run()
except Exception:
    STATUS.write_text(json.dumps({"success": False, "error": traceback.format_exc(), "log": log_lines},
                                 indent=2), encoding="utf-8")
    ue.log_error(traceback.format_exc())
    raise
else:
    STATUS.write_text(json.dumps(result, indent=2), encoding="utf-8")
