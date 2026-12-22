"""Import the street wall scans and refresh only M_kiln and M_limewash.

Run wall_layout.py outside UE after moving any street houses. Then run this
script in the UE Python commandlet. Set ASHFARM_REIMPORT_WALL_SCANS=1
only to rebuild the three texture arrays from the original JPGs.
No map, mesh or glazing data is saved.
"""

import os
import sys
from pathlib import Path

import unreal as ue

ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0, str(ROOT / "Tools/M04/Warehouse"))
try:
    import import_station as station
finally:
    sys.path.pop(0)

EDIT, LIB = station.MAT, station.LIB
CITY = station.PACKAGE + "/Materials"
WALLS = station.PACKAGE + "/Wallcoverings"
ART = station.ART / "Wallcoverings"
# Stable layer numbers shared with wall_layout and the asset credits.
LAYERS = (
    "decrepit_wallpaper",
    "peeling_painted_wall",
    "damaged_plaster",
    "blue_painted_planks",
    "worn_plaster_wall",
    "rusty_corrugated_iron",
    "yellow_plaster_02",
    "concrete_layers",
    "rebar_reinforced_concrete",
    "worn_planks",
    "rough_plaster_broken",
    "cracked_concrete_wall",
)
TC = ue.TextureCompressionSettings
CHANNELS = {
    "Diffuse": ("diff", TC.TC_DEFAULT),
    "Normal": ("nor_dx", TC.TC_NORMALMAP),
    "ARM": ("arm", TC.TC_MASKS),
}


def import_map(source, folder, name, compression, srgb):
    if not source.is_file():
        raise FileNotFoundError(source)
    station.TOOLS.import_asset_tasks([station.import_task(source, folder, name)])
    tex = station.load(folder + "/" + name)
    tex.set_editor_property("compression_settings", compression)
    tex.set_editor_property("srgb", srgb)
    if name == "T_Parcels":
        # A linear, uncompressed, point-sampled address map. A filtered value
        # would pick unrelated materials near corners and across alleys.
        tex.set_editor_property("filter", ue.TextureFilter.TF_NEAREST)
        tex.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("never_stream", True)
    size = 2048 if name == "T_Parcels" else 1024
    if (tex.blueprint_get_size_x(), tex.blueprint_get_size_y()) != (size, size):
        raise RuntimeError("Invalid image dimensions " + str(source))
    station.save(tex)
    return tex


def install_scans():
    folder = WALLS
    for name, (suffix, compression) in CHANNELS.items():
        srgb = name == "Diffuse"
        sources = [
            import_map(
                ART / f"{slug}_{suffix}_1k.jpg", folder + "/Sources", f"T_{slug}_{suffix}", compression, srgb
            )
            for slug in LAYERS
        ]
        array = _asset(folder, "TA_Wall_" + name, ue.Texture2DArray, ue.Texture2DArrayFactory)
        array.set_editor_property("source_textures", sources)
        array.set_editor_property("compression_settings", compression)
        array.set_editor_property("srgb", srgb)
        if list(array.get_editor_property("source_textures")) != sources:
            raise RuntimeError("Mismatched wall texture array " + name)
        station.save(array)
        ue.log(f"WALL_ARRAY {name} {len(sources)} {array.blueprint_get_built_texture_size()}")


def _asset(folder, name, cls, factory):
    path = folder + "/" + name
    if LIB.does_asset_exist(path):
        asset = station.load(path)
    else:
        asset = station.TOOLS.create_asset(name, folder, cls, factory())
    if not isinstance(asset, cls):
        raise RuntimeError("Missing or incompatible material " + path)
    return asset


def material(key, tint, dust):
    """UE tangent-space maps. The second, oblique scale hides tile boundaries."""
    mat = _asset(CITY, "M_" + key, ue.Material, ue.MaterialFactoryNew)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    EDIT.delete_all_material_expressions(mat)

    def node(kind, x, y, **props):
        op = EDIT.create_material_expression(mat, getattr(ue, "MaterialExpression" + kind), x, y)
        for prop, value in props.items():
            op.set_editor_property(prop, value)
        return op

    def wire(src, dst, pin):
        op, out = src if isinstance(src, tuple) else (src, "")
        if not EDIT.connect_material_expressions(op, out, dst, pin):
            raise RuntimeError(f"{key} connection failed at {dst}.{pin}")

    def result(src, channel):
        op, out = src if isinstance(src, tuple) else (src, "")
        if not EDIT.connect_material_property(op, out, getattr(ue.MaterialProperty, "MP_" + channel)):
            raise RuntimeError(key + "/" + channel)

    def pair(kind, a, b, x, y):
        op = node(kind, x, y)
        wire(a, op, "A")
        if isinstance(b, (float, int)):
            op.set_editor_property("const_b", float(b))
        else:
            wire(b, op, "B")
        return op

    def sample(slug, kind, uv, x, y):
        if slug == "Wall":
            channel = {"color": "Diffuse", "normaldx": "Normal", "orm": "ARM"}[kind]
            image = station.load(WALLS + "/TA_Wall_" + channel)
        else:
            image = dust
        sampler = {"color": "COLOR", "normaldx": "NORMAL", "orm": "MASKS"}[kind]
        if kind == "color" and not image.get_editor_property("srgb"):
            sampler = "LINEAR_COLOR"
        op = node(
            "TextureSample",
            x,
            y,
            texture=image,
            sampler_type=getattr(ue.MaterialSamplerType, "SAMPLERTYPE_" + sampler),
        )
        wire(uv, op, "UVs")
        return op

    def vector(rgb, x, y):
        return node("Constant3Vector", x, y, constant=ue.LinearColor(*rgb, 1))

    world = node("WorldPosition", -2950, 0)

    def projected(a, b, scale, y):
        # Coordinates in centimetres. Unlike a cube UV, the repeat interval
        # stays constant across narrow battens and an entire shed wall.
        axes = []
        for i, v in enumerate((a, b)):
            t = y + 240 * i
            axis = vector([c / scale for c in v], -2650, t)
            axes.append(pair("DotProduct", world, axis, -2380, t))
        return pair("AppendVector", *axes, -2060, y + 110)

    # The same lookup spans all NY_Fit tiles, piers and window returns.
    # wall_layout.py bakes 55 pixels per 48 m in plan X, 1 per 1.2 m
    # in plan Y. UE swaps those axes and measures positions in cm.
    origin = vector((24400, 62400, 0), -2950, 1070)
    pos = pair("Add", world, origin, -2700, 980)
    u = pair("DotProduct", pos, vector((0, 55 / (4800 * 2048), 0), -2690, 1190), -2450, 970)
    v = pair("DotProduct", pos, vector((1 / (120 * 2048), 0, 0), -2690, 1400), -2450, 1220)
    address = pair("AppendVector", u, v, -2200, 1030)
    parcel = node(
        "TextureSample",
        -1960,
        1040,
        texture=station.load(WALLS + "/T_Parcels"),
        sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE,
    )
    wire(address, parcel, "UVs")
    index = node("Round", -1380, 1080)
    wire(pair("Multiply", (parcel, "R"), 255 / 20, -1630, 1050), index, "")
    # One continuous vertical projection through the reveals and piers.
    # Wrapping is done within each array slice, including at low mips.
    coords = projected((1, 1, 0), (0, 0, -1), 335, -30)
    uv = pair("AppendVector", coords, index, -1830, 419)
    colour = sample("Wall", "color", uv, -1670, -187)
    orm = sample("Wall", "orm", uv, -1670, 244)
    normal = sample("Wall", "normaldx", uv, -1670, 678)
    pigment = [0.29 + 0.71 * station.srgb_to_linear(c / 255) for c in bytes.fromhex(tint)]
    # The dark red oxide scan has far lower reflectance than plaster.
    # Lift its midtones only, without flattening the other eleven surfaces.
    gap = pair("Subtract", index, LAYERS.index("rusty_corrugated_iron"), -1140, 1140)
    distance = node("Abs", -925, 1180)
    wire(gap, distance, "")
    iron = node("OneMinus", -693, 1180)
    wire(pair("Min", distance, 1., -915, 1340), iron, "")
    lighter = node("SquareRoot", -1360, -90)
    wire((colour, "RGB"), lighter, "")
    adjusted = node("LinearInterpolate", -1140, -225)
    wire((colour, "RGB"), adjusted, "A")
    wire(lighter, adjusted, "B")
    wire(pair("Multiply", iron, 0.48, -461, 1180), adjusted, "Alpha")
    albedo = pair("Multiply", adjusted, vector(pigment, -1160, 43), -924, -203)
    # A second, oblique dust layer varies the colour over several floors.
    cloud_uv = projected((0.81, 0.62, -0.183), (0.22, -0.38, -0.915), 1317, -831)
    cloud = sample("Concrete", "color", cloud_uv, -1660, -695)
    haze = pair("Multiply", (cloud, "R"), 0.62, -1335, -678)
    weight = pair("Add", haze, 0.78, -1080, -675)
    weathered = pair("Multiply", albedo, weight, -818, -215)
    # Pale dust settles in the grooves and keeps shaded corrugations readable.
    deposit = pair("Multiply", vector((0.058, 0.043, 0.031), -1040, -475), (cloud, "R"), -820, -485)
    result(pair("Add", weathered, deposit, -512, -235), "BASE_COLOR")
    result((orm, "R"), "AMBIENT_OCCLUSION")
    # Avoid pinprick white highlights at a grazing angle on the steel folds.
    result(pair("Max", (orm, "G"), 0.52, -765, 175), "ROUGHNESS")
    result(pair("Multiply", (orm, "B"), 0.36, -765, 384), "METALLIC")
    result((normal, "RGB"), "NORMAL")
    errors = EDIT.recompile_material(mat)
    if errors:
        raise RuntimeError(f"{key} failed to compile: {list(errors)}")
    station.save(mat)
    return mat


def refresh_walls():
    import_map(ART / "Parcels.png", WALLS, "T_Parcels", TC.TC_GRAYSCALE, False)
    dust = station.load(station.PACKAGE + "/Textures/T_concrete_wall_009_color")
    for channel, (suffix, compression) in CHANNELS.items():
        array = station.load(WALLS + "/TA_Wall_" + channel)
        layers = [tex.get_name() for tex in array.get_editor_property("source_textures")]
        if layers != [f"T_{slug}_{suffix}" for slug in LAYERS]:
            raise RuntimeError(f"Incorrect {channel} layer order: {layers}")
    material("kiln", "f5d9c8", dust)
    material("limewash", "bacbd8", dust)
    ue.log("WALL_FINISHES_PASS")


if __name__ == "__main__":
    if os.getenv("ASHFARM_REIMPORT_WALL_SCANS") == "1":
        install_scans()
    refresh_walls()
