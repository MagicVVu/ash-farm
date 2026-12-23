"""Run in the UE editor Python console or the PythonScript commandlet.

Imports ArtSource/Greyline and installs the station on Main. Set
ASHFARM_STATION_ASSETS_ONLY=1 to import meshes and materials in a content-only host.
ASHFARM_STATION_MAP_ONLY=1 installs the existing Blueprint on the team's Main map.
ASHFARM_LOOK_ONLY=1 updates the existing environment and its two custom materials.
"""
import json
import os
from pathlib import Path

import unreal as ue


PROJECT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
ART = Path(os.environ.get("ASHFARM_STATION_ART", PROJECT / "ArtSource" / "Greyline"))
PACKAGE = "/Game/0_/Warehouse/Greyline"
MAIN = "/Game/0_/Maps/Main"
BP_PATH = PACKAGE + "/BP_Warehouse"
LABEL = "M04_Greyline_Warehouse"
GROUND_LABEL = "M04_Greyline_ServiceGround"
PLACEHOLDER = "Warehouse_M05_01"
LIB = ue.EditorAssetLibrary
MAT = ue.MaterialEditingLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()


def ue_position(value):
    # Measured using the same FBX options and an asymmetric (37,89,17) cm probe.
    return ue.Vector(value[0], -value[1], value[2])


def import_task(file, folder, name, options=None):
    task = ue.AssetImportTask()
    task.filename = str(file)
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.save = False
    task.replace_existing = True
    task.replace_existing_settings = True
    if options:
        task.options = options
        task.factory = ue.FbxFactory()
    return task


def save(asset):
    if not LIB.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_path_name())


def load(path):
    asset = LIB.load_asset(path)
    if not asset:
        raise RuntimeError("Missing asset " + path)
    return asset


def texture_assets(materials, reuse=False):
    textures = {}
    for slug in sorted({m["texture"] for m in materials.values() if m.get("texture")}):
        for kind in ("color", "normaldx", "orm"):
            name = "T_" + slug + "_" + kind
            source = ART / "Textures" / (slug + "_" + kind + ".jpg")
            if not source.is_file():
                raise RuntimeError("Missing texture source " + str(source))
            folder = PACKAGE + "/Textures"
            if reuse and LIB.does_asset_exist(folder + "/" + name):
                textures[slug, kind] = load(folder + "/" + name)
                continue
            TOOLS.import_asset_tasks([import_task(source, folder, name)])
            tex = load(folder + "/" + name)
            compression = {"color": ue.TextureCompressionSettings.TC_DEFAULT,
                           "normaldx": ue.TextureCompressionSettings.TC_NORMALMAP,
                           "orm": ue.TextureCompressionSettings.TC_MASKS}
            tex.set_editor_property("compression_settings", compression[kind])
            tex.set_editor_property("srgb", kind == "color")
            save(tex)
            textures[slug, kind] = tex
    if "spall_tarmac" in materials:
        name="T_NY_spall"
        folder=PACKAGE+"/Textures"
        path=folder+"/"+name
        if not reuse or not LIB.does_asset_exist(path):
            TOOLS.import_asset_tasks([import_task(ART/"Textures/NY_spall.png",folder,name)])
            mask=load(path)
            mask.set_editor_property("compression_settings",ue.TextureCompressionSettings.TC_MASKS)
            mask.set_editor_property("srgb",False)
            save(mask)
        textures["spall","data"]=load(path)
    return textures


def srgb_to_linear(x):
    return x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4


def make_material(key, spec, textures):
    name = "M_" + key
    folder = PACKAGE + "/Materials"
    path = folder + "/" + name
    mat = LIB.load_asset(path) if LIB.does_asset_exist(path) else TOOLS.create_asset(
        name, folder, ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError("Could not create " + path)
    MAT.delete_all_material_expressions(mat)
    if key == "glass":
        mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("two_sided", True)

    def node(cls, x, y):
        return MAT.create_material_expression(mat, cls, x, y)

    def scalar(value, x, y):
        e = node(ue.MaterialExpressionConstant, x, y)
        e.set_editor_property("r", value)
        return e

    def connect(source, output, dest, pin):
        if not MAT.connect_material_expressions(source, output, dest, pin):
            raise RuntimeError("Invalid material connection: " + key + "/" + pin)

    def prop(source, output, dest):
        if not MAT.connect_material_property(source, output, dest):
            raise RuntimeError("Invalid material property: " + key + "/" + str(dest))

    def sampled(kind, sampler, y):
        e = node(ue.MaterialExpressionTextureSample, -860, y)
        # UE can detect desaturated fabric as linear on import.
        if kind == "color" and not textures[slug, kind].get_editor_property("srgb"):
            sampler = ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
        e.set_editor_property("texture", textures[slug, kind])
        e.set_editor_property("sampler_type", sampler)
        return e

    def scale(e, value, x, y, pin=""):
        op=node(ue.MaterialExpressionMultiply,x,y)
        op.set_editor_property("const_b",value)
        connect(e,pin,op,"A")
        return op

    def offset(e, value, x, y):
        op=node(ue.MaterialExpressionAdd,x,y)
        op.set_editor_property("const_b",value)
        connect(e,"",op,"A")
        return op

    def pair(cls,a,b,x,y,pin_a="",pin_b=""):
        op=node(cls,x,y)
        connect(a,pin_a,op,"A")
        connect(b,pin_b,op,"B")
        return op

    def clamp(e,x,y):
        output=node(ue.MaterialExpressionSaturate,x,y)
        connect(e,"",output,"")
        return output

    if key.startswith(("fault_", "circuit_")):
        # A slow sag and two weaker, incommensurate harmonics. Use the same
        # absolute render time in the tube shader and projected light function.
        channel=key.split("_")[1]
        phase,period={"warm":(1.33,4.51),"cyan":(.22,3.91),"amber":(3.11,5.21)}[channel]
        clock=offset(node(ue.MaterialExpressionTime,-1860,-240),phase,-1660,-240)
        waves=[]
        for i,(seconds,weight) in enumerate(((period,1.),(period*.459,.47),(period*.188,.29))):
            wave=node(ue.MaterialExpressionSine,-1460,-640+i*192)
            wave.set_editor_property("period",seconds)
            connect(clock,"",wave,"")
            waves.append(scale(wave,weight,-1290,-640+i*192))
        total=pair(ue.MaterialExpressionAdd,waves[0],waves[1],-1120,-602)
        total=pair(ue.MaterialExpressionAdd,total,waves[2],-953,-526)
        pulse=clamp(offset(scale(total,2.43,-792,-500),1.70,-602,-500),-430,-500)
        if key.startswith("circuit_"):
            mat.set_editor_property("material_domain",ue.MaterialDomain.MD_LIGHT_FUNCTION)
            prop(pulse,"",ue.MaterialProperty.MP_EMISSIVE_COLOR)
        else:
            tint=node(ue.MaterialExpressionConstant3Vector,-810,-118)
            tint.set_editor_property("constant",ue.LinearColor(*[srgb_to_linear(v) for v in spec["color"]],1))
            prop(scale(tint,.042,-330,-15),"",ue.MaterialProperty.MP_BASE_COLOR)
            tube=pair(ue.MaterialExpressionMultiply,tint,pulse,-247,-335)
            prop(scale(tube,spec["emission"],-62,-335),"",ue.MaterialProperty.MP_EMISSIVE_COLOR)
            prop(scalar(.39,-240,136),"",ue.MaterialProperty.MP_ROUGHNESS)
        MAT.recompile_material(mat)
        save(mat)
        return mat

    if key=="windblown":
        mat.set_editor_property("blend_mode",ue.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("two_sided",True)
        tint=node(ue.MaterialExpressionConstant3Vector,-340,-270)
        tint.set_editor_property("constant",ue.LinearColor(.93,.524,.209,1))
        prop(tint,"",ue.MaterialProperty.MP_BASE_COLOR)
        # Low scattering floor at dusk. Daylight comes from the actual sky.
        prop(scale(tint,.027,-135,-165),"",ue.MaterialProperty.MP_EMISSIVE_COLOR)
        slug="dirt_aerial_03"
        layers=[]
        for i,(u,v,speed) in enumerate(((1.,.56,-.22),(1.94,.81,-.32))):
            uv=node(ue.MaterialExpressionTextureCoordinate,-1440,120+i*340)
            uv.set_editor_property("u_tiling",u)
            uv.set_editor_property("v_tiling",v)
            pan=node(ue.MaterialExpressionPanner,-1160,120+i*340)
            pan.set_editor_property("speed_x",speed)
            pan.set_editor_property("speed_y",.023 if i else -.016)
            connect(uv,"",pan,"Coordinate")
            earth=sampled("color",ue.MaterialSamplerType.SAMPLERTYPE_COLOR,120+i*340)
            connect(pan,"",earth,"UVs")
            layers.append(earth)
        field=pair(ue.MaterialExpressionAdd,layers[0],layers[1],-590,272,"R","R")
        wisps=clamp(scale(offset(field,-.304,-396,272),7.4,-233,272),-62,272)
        shade=node(ue.MaterialExpressionVertexColor,-152,542)
        falloff=pair(ue.MaterialExpressionMultiply,wisps,shade,125,310,"","R")
        density=node(ue.MaterialExpressionScalarParameter,85,596)
        density.set_editor_property("parameter_name","Suspension")
        density.set_editor_property("default_value",1.)
        opacity=pair(ue.MaterialExpressionMultiply,falloff,density,307,351)
        soft=node(ue.MaterialExpressionDepthFade,518,348)
        soft.set_editor_property("fade_distance_default",82.)
        connect(opacity,"",soft,"Opacity")
        prop(soft,"",ue.MaterialProperty.MP_OPACITY)
        MAT.recompile_material(mat)
        save(mat)
        return mat

    if key == "sidereal":
        # Keep the modelled rings depth-tested. Scatter the current sky through
        # the limb so the unlit mesh shares the sky's day/night colour.
        mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property("two_sided", False)
        mat.set_editor_property("is_sky", False)
        stars = node(ue.MaterialExpressionVertexColor, -720, -210)
        bands = node(ue.MaterialExpressionMultiply, -460, -210)
        connect(stars, "", bands, "A")
        connect(scalar(.42, -720, -70), "", bands, "B")
        sky = node(ue.MaterialExpressionSkyAtmosphereViewLuminance, -720, 80)
        haze = node(ue.MaterialExpressionMultiply, -460, 80)
        connect(sky, "", haze, "A")
        connect(scalar(.78, -720, 220), "", haze, "B")
        planet = node(ue.MaterialExpressionAdd, -220, -70)
        connect(bands, "", planet, "A")
        connect(haze, "", planet, "B")
        prop(planet, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
        MAT.recompile_material(mat)
        save(mat)
        return mat
    color = node(ue.MaterialExpressionConstant3Vector, -850, -280)
    slug = spec.get("texture")
    tint = [srgb_to_linear(v) for v in spec["color"][:3]]
    if key == "alluvium":
        # UV0 covers 22.5 m. A non-integer ratio keeps the pebbles out of phase with larger marks.
        attr = node(ue.MaterialExpressionVertexColor, -1360, -570)
        uv = node(ue.MaterialExpressionTextureCoordinate, -1540, 450)
        uv.set_editor_property("u_tiling", 8.65)
        uv.set_editor_property("v_tiling", 8.65)

        def layer(kind, sampler, y):
            soil = sampled(kind, sampler, y)
            rock = node(ue.MaterialExpressionTextureSample, -860, y+245)
            rock.set_editor_property("texture", textures["dry_ground_rocks", kind])
            rock.set_editor_property("sampler_type", sampler)
            connect(uv, "", rock, "UVs")
            blend = node(ue.MaterialExpressionLinearInterpolate, -490, y)
            connect(soil, "RGB", blend, "A")
            connect(rock, "RGB", blend, "B")
            connect(attr, "R", blend, "Alpha")
            return blend

        color.set_editor_property("constant", ue.LinearColor(1.14,1.17,1.32,1))
        light = node(ue.MaterialExpressionMultiply, -530, -280)
        connect(attr, "G", light, "A")
        connect(color, "", light, "B")
        base = node(ue.MaterialExpressionMultiply, -220, -180)
        connect(layer("color", ue.MaterialSamplerType.SAMPLERTYPE_COLOR, 0), "", base, "A")
        connect(light, "", base, "B")
        prop(base, "", ue.MaterialProperty.MP_BASE_COLOR)
        normal = node(ue.MaterialExpressionNormalize, -200, 520)
        connect(layer("normaldx", ue.MaterialSamplerType.SAMPLERTYPE_NORMAL, 510), "", normal, "")
        prop(normal, "", ue.MaterialProperty.MP_NORMAL)
        packed = layer("orm", ue.MaterialSamplerType.SAMPLERTYPE_MASKS, 1020)
        for channel, dest in (("r",ue.MaterialProperty.MP_AMBIENT_OCCLUSION),
                              ("g",ue.MaterialProperty.MP_ROUGHNESS)):
            mask = node(ue.MaterialExpressionComponentMask, -210, 960 if channel == "r" else 1170)
            for c in "rgba":
                mask.set_editor_property(c, c==channel)
            connect(packed, "", mask, "")
            # Sand should stay powdery at grazing angles, even on the darker
            # tracks. Retain the scanned roughness variation above the floor.
            if channel == "g":
                rough = node(ue.MaterialExpressionMax, 10, 1170)
                rough.set_editor_property("const_b", .76)
                connect(mask, "", rough, "A")
                mask = rough
            prop(mask, "", dest)
        prop(scalar(.22, -210, 820), "", ue.MaterialProperty.MP_SPECULAR)
        MAT.recompile_material(mat)
        save(mat)
        return mat
    if key=="dune_sand":
        # The soil scan is quite dark. Preserve its microrelief, lift its
        # albedo for the sun-bleached, wind-sorted grains along the gutters.
        tint=[2.9,2.16,1.30]
    elif slug:
        strength = {"concrete":.48,"olive":.94,"shop_floor":.49,
                    "oxblood":.98,"patina":.97}.get(key,.71)
        tint = [1 - strength + strength * v for v in tint]
    color.set_editor_property("constant", ue.LinearColor(*tint, 1))
    base = color
    if slug:
        base = node(ue.MaterialExpressionMultiply, -360, -190)
        connect(sampled("color", ue.MaterialSamplerType.SAMPLERTYPE_COLOR, -50), "RGB", base, "A")
        connect(color, "", base, "B")
        prop(sampled("normaldx", ue.MaterialSamplerType.SAMPLERTYPE_NORMAL, 190), "RGB", ue.MaterialProperty.MP_NORMAL)
        orm = sampled("orm", ue.MaterialSamplerType.SAMPLERTYPE_MASKS, 410)
        prop(orm, "R", ue.MaterialProperty.MP_AMBIENT_OCCLUSION)
        prop(orm, "G", ue.MaterialProperty.MP_ROUGHNESS)
        prop(orm, "B", ue.MaterialProperty.MP_METALLIC)
    else:
        prop(scalar(spec["roughness"], -350, 90), "", ue.MaterialProperty.MP_ROUGHNESS)
        prop(scalar(spec["metallic"], -350, 220), "", ue.MaterialProperty.MP_METALLIC)
    if key == "sash":
        # NY_print rows 720..1423 are a flat window impostor on the original
        # facade tiles. Keep the other atlas regions (intercoms, louvers) at
        # every distance. Individual panes replace the printed bays nearby.
        uv = node(ue.MaterialExpressionTextureCoordinate, -1240, 960)
        row = node(ue.MaterialExpressionComponentMask, -1000, 960)
        for c in "rgba":
            row.set_editor_property(c, c == "g")
        connect(uv, "", row, "")
        eye = node(ue.MaterialExpressionCameraPositionWS, -1390, 1190)
        pos = node(ue.MaterialExpressionWorldPosition, -1390, 1370)
        dist = pair(ue.MaterialExpressionDistance, eye, pos, -1130, 1240)
        edge = 1424. / 2048.
        # Keep in sync with DistrictDrawCm in FarmGlazing.cpp.
        far = scale(dist, edge / 17500., -870, 1240)
        keep = pair(ue.MaterialExpressionMax, row, far, -550, 990)
        mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
        mat.set_editor_property("opacity_mask_clip_value", edge)
        prop(keep, "", ue.MaterialProperty.MP_OPACITY_MASK)
    if key.startswith("spall_"):
        # Uniform world projection on the road, curb, paint and repair plates.
        # A second, wider mask breaks repetition without hiding lane markings.
        def field(period, y):
            uv=node(ue.MaterialExpressionTextureCoordinate,-1360,y)
            uv.set_editor_property("u_tiling",2./period)
            uv.set_editor_property("v_tiling",2./period)
            data=node(ue.MaterialExpressionTextureSample,-1110,y)
            data.set_editor_property("texture",textures["spall","data"])
            data.set_editor_property("sampler_type",ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
            connect(uv,"",data,"UVs")
            return data
        hairline=field(15.37,840)
        bank=field(38.27,1190)
        strength=.64 if key=="spall_floor" else .98
        fine=scale(hairline,strength,-794,820,"R")
        fine=offset(fine,1-strength,-582,837)
        exposed=pair(ue.MaterialExpressionMultiply,base,fine,-309,762)
        dust=pair(ue.MaterialExpressionAdd,scale(hairline,.38,-781,1090,"G"),
                  scale(bank,.66,-743,1290,"G"),-515,1160)
        mix=node(ue.MaterialExpressionLinearInterpolate,-36,794)
        sand=node(ue.MaterialExpressionConstant3Vector,-409,982)
        sand.set_editor_property("constant",ue.LinearColor(.41,.247,.102,1))
        connect(exposed,"",mix,"A")
        connect(sand,"",mix,"B")
        connect(clamp(dust,-285,1210),"",mix,"Alpha")
        base=mix
        if key in ("spall_old_paint","spall_paper"):
            chips=pair(ue.MaterialExpressionMultiply,hairline,bank,-475,1460,"B","B")
            mat.set_editor_property("blend_mode",ue.BlendMode.BLEND_MASKED)
            mat.set_editor_property("opacity_mask_clip_value",.27)
            prop(chips,"",ue.MaterialProperty.MP_OPACITY_MASK)
    prop(base, "", ue.MaterialProperty.MP_BASE_COLOR)
    if key == "glass":
        prop(scalar(.20, -310, 330), "", ue.MaterialProperty.MP_OPACITY)
    if spec.get("emission", 0) > 0:
        emission = node(ue.MaterialExpressionMultiply, -180, -470)
        connect(base, "", emission, "A")
        connect(scalar(spec["emission"], -510, -485), "", emission, "B")
        prop(emission, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    MAT.recompile_material(mat)
    save(mat)
    return mat


def configure_detail_tile(mesh):
    # The NY_Fit layer is visual trim. Main already excludes these meshes
    # from distance-field lighting, shadows and collision. The underlying
    # borough shells still supply all three.
    if not mesh.get_name().startswith("SM_NY_Fit_"):
        raise ValueError(mesh.get_name())
    editor = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    options = editor.get_lod_build_settings(mesh, 0)
    if options.get_editor_property("distance_field_resolution_scale") == 0:
        return False
    options.set_editor_property("distance_field_resolution_scale", 0.0)
    editor.set_lod_build_settings(mesh, 0, options)
    return True


def import_meshes(groups, materials, scenery=False, source=None, folder=None, smooth=False, reset_slots=False):
    # Legacy FBX puts each combined mesh into the verified x,-y,z coordinate system.
    ue.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    options = ue.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = ue.FBXImportType.FBXIT_STATIC_MESH
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_animations = False
    options.import_materials = False
    options.import_textures = False
    if reset_slots:
        options.reset_to_fbx_on_material_conflict = True
    data = options.static_mesh_import_data
    data.combine_meshes = True
    data.convert_scene = True
    data.convert_scene_unit = True
    data.force_front_x_axis = False
    data.transform_vertex_to_absolute = True
    data.auto_generate_collision = False
    if scenery:
        data.set_editor_property("vertex_color_import_option",ue.VertexColorImportOption.REPLACE)
        data.set_editor_property("generate_lightmap_u_vs",False)
    if smooth:
        data.normal_import_method = ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        data.set_editor_property("generate_lightmap_u_vs",False)
        data.one_convex_hull_per_ucx = True
    folder = folder or PACKAGE + "/Meshes"
    source = source or ART / ("Basin" if scenery else "Export")
    tasks = [import_task(source / group["file"], folder, "SM_" + group["name"], options) for group in groups]
    TOOLS.import_asset_tasks(tasks)
    meshes = {}
    for group in groups:
        mesh = load(folder + "/SM_" + group["name"])
        # Iterating a UE array yields copies of StaticMaterial. Keep the
        # modified structs, including any slots just added by FBX reimport.
        slots = list(mesh.get_editor_property("static_materials"))
        if not slots:
            raise RuntimeError("No material slots on " + group["name"])
        # Commit one slot array per mesh. set_material for every slot forces
        # UE to rebuild distance fields repeatedly on large architectural parts.
        for slot in slots:
            key = str(slot.material_slot_name)
            if key not in materials:
                key = str(slot.imported_material_slot_name)
            if key not in materials:
                raise RuntimeError("Unmapped FBX material on " + group["name"] + ": " + key)
            if group["name"]=="NY_Streets" and "spall_"+key in materials:
                key="spall_"+key
            slot.set_editor_property("material_interface", materials[key])
        mesh.set_editor_property("static_materials", slots)
        for i,slot in enumerate(slots):
            if mesh.get_material(i) != slot.material_interface:
                raise RuntimeError(f"Material assignment failed on {group['name']} slot {i}")
        if scenery and group["name"].startswith("NY_Fit_"):
            configure_detail_tile(mesh)
        if (scenery and "motion" not in group and not group["name"].startswith("NY_Fit_")
                and group["name"] not in ("Scrub", "Meridian", "NY_Dust", "NY_Erosion")):
            body = mesh.get_editor_property("body_setup")
            body.set_editor_property("collision_trace_flag",ue.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        save(mesh)
        meshes[group["name"]] = mesh
    return meshes


def create_blueprint(spec, meshes):
    if LIB.does_asset_exist(BP_PATH):
        bp = load(BP_PATH)
    else:
        factory = ue.BlueprintFactory()
        factory.set_editor_property("parent_class", ue.AshFarmWarehouse)
        bp = TOOLS.create_asset("BP_Warehouse", PACKAGE, ue.Blueprint, factory)
    if not bp:
        raise RuntimeError("Could not create warehouse Blueprint")
    bp.modify()
    ue.BlueprintEditorLibrary.compile_blueprint(bp)
    default = ue.get_default_object(bp.generated_class())
    default.modify()
    parts, boxes = [], []
    for group in spec["groups"]:
        part = ue.AshFarmStationPart()
        part.set_editor_property("part_id", group["name"])
        part.set_editor_property("mesh", meshes[group["name"]])
        part.set_editor_property("location", ue_position(group["pivot"]))
        parts.append(part)
        for solid in group.get("collision", []):
            box = ue.AshFarmStationBlocker()
            box.set_editor_property("part_id", group["name"])
            box.set_editor_property("center", ue_position(solid["center"]))
            box.set_editor_property("extent", ue.Vector(*[v / 2 for v in solid["size"]]))
            boxes.append(box)
    default.set_editor_property("station_parts", parts)
    default.set_editor_property("station_blockers", boxes)
    default.set_editor_property("station_markers", {ue.Name(k): ue_position(p) for k, p in spec["markers"].items()})
    default.rebuild_station_layout()
    save(bp)
    return bp


def main_actors():
    return list(ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors())


def farm_snapshot(actors):
    def ref(obj):
        return obj.get_path_name() if obj else None

    result = {}
    for actor in actors:
        details = ()
        if isinstance(actor, ue.PlantBed):
            details = (actor.get_editor_property("bed_id"), str(actor.get_editor_property("seed_row")),
                       actor.get_editor_property("plant_on_begin_play"), ref(actor.get_editor_property("plant_config_table")),
                       ref(actor.get_editor_property("debug_harvest_receiver")))
        elif isinstance(actor, ue.HandPump):
            details = (ref(actor.get_editor_property("debug_target_bed")),)
        elif actor.get_name() == "Floor_0":
            details = tuple(str(tag) for tag in actor.get_editor_property("tags"))
        elif not (isinstance(actor, (ue.M03HarvestReceiver, ue.PlayerStart)) or
                  actor.get_actor_label() == "FarmNavBounds_M05"):
            continue
        p, rot, scale = actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()
        result[actor.get_name()] = (actor.get_actor_label(), ref(actor.get_class()),
                                    (p.x, p.y, p.z, rot.pitch, rot.yaw, rot.roll, scale.x, scale.y, scale.z), details)
    return result


def install_indoor_lighting(editor, station, lights):
    """Only maintain the practicals owned by this station, including during a re-import."""
    prefix = "GL_Interior_"
    pose = station.get_actor_transform()
    keep = ue.AttachmentRule.KEEP_WORLD
    owned = {a.get_actor_label(): a for a in main_actors()
             if isinstance(a, ue.RectLight) and a.get_attach_parent_actor() == station
             and a.get_actor_label().startswith(prefix)}
    for light in lights:
        label = prefix + light["name"]
        loc = pose.transform_location(ue_position(light["loc"]))
        target = pose.transform_location(ue_position(light["aim"]))
        rot = ue.MathLibrary.find_look_at_rotation(loc, target)
        actor = owned.pop(label, None)
        if actor is None:
            actor = editor.spawn_actor_from_class(ue.RectLight, loc, rot)
            actor.set_actor_label(label)
            actor.set_folder_path("Greyline/Interior")
        comp = actor.get_component_by_class(ue.RectLightComponent)
        comp.set_mobility(ue.ComponentMobility.MOVABLE)
        actor.set_actor_location_and_rotation(loc, rot, False, True)
        if actor.get_attach_parent_actor() != station:
            actor.attach_to_actor(station, "", keep, keep, keep, False)
        comp.set_editor_property("intensity_units", ue.LightUnits.LUMENS)
        comp.set_editor_property("source_width", float(light["width"]))
        comp.set_editor_property("source_height", float(light["height"]))
        comp.set_editor_property("use_temperature", True)
        comp.set_editor_property("temperature", float(light["kelvin"]))
        comp.set_editor_property("attenuation_radius", float(light["radius"]))
        comp.set_editor_property("cast_shadows", True)
        comp.set_editor_property("volumetric_scattering_intensity", .58)
        comp.set_editor_property("intensity", float(light["lumens"]))
        comp.set_editor_property("max_draw_distance", 3600.0)
        comp.set_editor_property("max_distance_fade_range", 650.0)
    for obsolete in owned.values():
        editor.destroy_actor(obsolete)


def install_on_main(bp):
    world = ue.EditorLoadingAndSavingUtils.load_map(MAIN)
    if not world:
        raise RuntimeError("Could not load Main")
    actors = main_actors()
    beds = [a for a in actors if isinstance(a, ue.PlantBed)]
    wells = [a for a in actors if isinstance(a, ue.HandPump)]
    receivers = [a for a in actors if isinstance(a, ue.M03HarvestReceiver)]
    if (len(beds), len(wells), len(receivers)) != (6, 1, 1):
        raise RuntimeError("Main must load the six existing beds, original well and original M03 receiver")
    previous_farm = farm_snapshot(actors)
    editor = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    matches = [a for a in actors if a.get_actor_label() == LABEL]
    if len(matches) > 1 or (matches and matches[0].get_class() != bp.generated_class()):
        raise RuntimeError("The named station is ambiguous")
    # Replace only the original native M05 stand-in. Never delete a teammate's custom warehouse.
    others = [a for a in actors if isinstance(a, ue.AshFarmWarehouse) and a not in matches]
    if others and (len(others) != 1 or others[0].get_actor_label() != PLACEHOLDER or
                   others[0].get_class() != ue.AshFarmWarehouse.static_class()):
        raise RuntimeError("Unexpected warehouse on Main. Check its references before replacing it.")
    # The entrance faces -X toward the farm. The apron overlaps the original floor.
    position, facing = ue.Vector(1520, -1760, 16), ue.Rotator(yaw=90)
    station = matches[0] if matches else editor.spawn_actor_from_class(bp.generated_class(), position, facing)
    if not station:
        raise RuntimeError("Station did not spawn")
    station.set_actor_label(LABEL)
    station.set_actor_location_and_rotation(position, facing, False, True)
    station.rebuild_station_layout()
    if not station.get_components_by_tag(ue.StaticMeshComponent, "Shell"):
        raise RuntimeError("Warehouse layout not constructed; Main was not saved")
    # The new pedestrian ramp crosses the old edge. Underlap Floor_0 without
    # ever taking its construction traces or its FarmGround tag.
    grounds = [a for a in actors if a.get_actor_label() == GROUND_LABEL]
    if len(grounds) > 1:
        raise RuntimeError("Duplicate service ground")
    floor = next((a for a in actors if a.get_name() == "Floor_0"), None)
    if not floor:
        raise RuntimeError("Original Main floor missing")
    ground_pos = ue.Vector(1240, -1760, floor.get_actor_location().z - .6)
    ground = grounds[0] if grounds else editor.spawn_actor_from_class(ue.StaticMeshActor, ground_pos)
    ground.set_actor_label(GROUND_LABEL)
    ground.set_actor_location(ground_pos, False, True)
    ground.static_mesh_component.set_static_mesh(floor.static_mesh_component.static_mesh)
    ground.set_actor_scale3d(ue.Vector(2.4, 2.12, floor.get_actor_scale3d().z))
    for i in range(floor.static_mesh_component.get_num_materials()):
        ground.static_mesh_component.set_material(i, floor.static_mesh_component.get_material(i))
    if others and not editor.destroy_actor(others[0]):
        raise RuntimeError("Could not replace the M05 stand-in")
    if os.environ.get("ASHFARM_INTERIOR_ONLY") != "1" and (ART / "Basin" / "basin.json").is_file():
        install_basin(editor, floor, ground)
    lights = json.loads((ART / "Export" / "station.json").read_text(encoding="utf-8-sig")).get("lights", [])
    install_indoor_lighting(editor, station, lights)
    if farm_snapshot(main_actors()) != previous_farm:
        raise RuntimeError("Farm references changed while replacing the warehouse. Main was not saved.")
    if not ue.EditorLoadingAndSavingUtils.save_map(world, MAIN):
        raise RuntimeError("Saving Main failed")
    if not ue.EditorLoadingAndSavingUtils.load_map(MAIN):
        raise RuntimeError("Could not reopen saved Main")
    persisted = main_actors()
    if farm_snapshot(persisted) != previous_farm:
        raise RuntimeError("Saved Main differs in the preexisting farm setup")
    stations = [a for a in persisted if isinstance(a, ue.AshFarmWarehouse)]
    if (len(stations) != 1 or stations[0].get_actor_label() != LABEL or
            stations[0].get_class() != bp.generated_class() or
            not stations[0].get_components_by_tag(ue.StaticMeshComponent, "Shell")):
        raise RuntimeError("Saved Main did not restore the assembled station")
    fixtures = [a for a in persisted if isinstance(a, ue.RectLight)
                and a.get_actor_label().startswith("GL_Interior_") and a.get_attach_parent_actor() == stations[0]]
    if len(fixtures) != len(lights):
        raise RuntimeError("Main did not preserve the warehouse light attachments")
    ue.log("ASHFARM_GREYLINE_INTERIOR lights=%d" % len(fixtures))


def basin_spec():
    return json.loads((ART / "Basin" / "basin.json").read_text(encoding="utf-8"))


def install_basin(editor, floor, ground):
    import sys
    sys.path.insert(0, str(PROJECT / "Tools/M04/Warehouse"))
    try:
        import ny_plan
    finally:
        sys.path.pop(0)
    # Preserve the template's collision, build area and all existing references.
    # Only the terrain is drawn. No grid, overlap or exposed slab edges.
    for support in (floor, ground):
        support.static_mesh_component.set_visibility(False, False)
        support.static_mesh_component.set_editor_property("cast_shadow", False)
    actors = main_actors()
    for old in list(actors):
        if old.get_actor_label() in ("Greyline_NY_Harbor","Greyline_NY_Staten"):
            if not isinstance(old,ue.StaticMeshActor) or not editor.destroy_actor(old):
                raise RuntimeError("Unable to retire former coastal scenery")
            actors.remove(old)
    # Fill the old southern settlement's footprint with the same soil tile.
    for group in basin_spec()["groups"]+[dict(name="SouthSalt")]:
        name = group["name"]
        label = "Greyline_" + name
        mesh = load(PACKAGE + "/Meshes/SM_" + ("Basin" if name=="SouthSalt" else name))
        existing = [a for a in actors if a.get_actor_label() == label]
        if len(existing)>1 or (existing and not isinstance(existing[0],ue.StaticMeshActor)):
            raise RuntimeError("Conflicting scenery actor " + label)
        motion = group.get("motion")
        kind = ue.GreylineMovingMesh if motion else ue.StaticMeshActor
        x,y,z = motion["position"] if motion else (0,0,0)
        if not name.startswith("NY_") and name not in ("Basin","Windbreak","Meridian","Meteors","Starport"):
            x,y,z = ny_plan.basin_world(x,y,z)
        loc = ue.Vector(y,x,z)
        actor = existing[0] if existing else editor.spawn_actor_from_class(kind, loc)
        if actor.get_class() != kind.static_class():
            raise RuntimeError("Unexpected scenery class for " + label)
        actor.set_actor_label(label)
        folder = "Greyline/Basin/Motion" if motion else "Greyline/Basin"
        if name.startswith("NY_") or name=="Starport":
            folder = "Greyline/New York"
        actor.set_folder_path(folder)
        if name=="Meridian":
            # Keep the same angular size over the farm, well beyond the expanded city.
            actor.set_actor_scale3d(ue.Vector(4.,4.,4.))
        actor.set_actor_location_and_rotation(loc,ue.Rotator(yaw=90),False,True)
        comp = actor.static_mesh_component
        comp.set_static_mesh(mesh)
        comp.set_collision_profile_name("NoCollision")
        if motion:
            comp.set_mobility(ue.ComponentMobility.MOVABLE)
            actor.set_editor_property("local_axis",ue_position(motion["axis"]))
            actor.set_editor_property("degrees_per_second",float(motion["speed"]))
            actor.set_editor_property("lift_cm",float(motion["lift"]))
            actor.set_editor_property("period_seconds",float(motion["period"]))
        elif name not in ("Scrub","Meridian","NY_Dust","NY_Erosion"):
            # Hit the actual surface for right-click travel. Only Floor_0 has FarmGround.
            comp.set_collision_profile_name("BlockAll")
        if name=="NY_Dust":
            actor.set_editor_property("tags",["GreylineDriftingSand"])
            comp.set_editor_property("affect_distance_field_lighting",False)
        if name in ("Meridian","Meteors","NY_Dust","NY_Erosion"):
            comp.set_editor_property("cast_shadow",False)
    install_site_lights(editor,actors,ny_plan)
    install_hall_lights(editor,actors,ny_plan)
    tune_light(actors)


def install_hall_lights(editor,actors,ny_plan):
    """Short-range ceiling fixtures inside the five Manhattan halls."""
    for name,eye,aim,rgb in (
        ("Empire",(216,499.6,4.15),(216,504.2,1.3),(255,199,138)),
        ("Chrysler",(312,618,4.15),(312,622,1.2),(218,229,236)),
        ("Trade",(72,138,4.15),(72,141,1.1),(152,218,243)),
        ("Flatiron",(264,379,4.15),(264,383,1.1),(255,210,153)),
        ("Times",(72,659.45,3.98),(72,665,1.3),(255,191,132)),
    ):
        label = "GL_Site_NY_Hall"+name
        x,y,z = ny_plan.world(*eye)
        u,v,w = ny_plan.world(*aim)
        loc = ue.Vector(y,x,z)
        angle = ue.MathLibrary.find_look_at_rotation(loc,ue.Vector(v,u,w))
        actor = next((a for a in actors if a.get_actor_label()==label), None)
        if not actor:
            actor = editor.spawn_actor_from_class(ue.RectLight,loc,angle)
            actor.set_actor_label(label)
            actor.set_folder_path("Greyline/New York/Interiors")
        comp = actor.get_component_by_class(ue.RectLightComponent)
        comp.set_mobility(ue.ComponentMobility.MOVABLE)
        actor.set_actor_location_and_rotation(loc,angle,False,True)
        comp.set_editor_property("intensity_units",ue.LightUnits.LUMENS)
        comp.set_editor_property("light_color",ue.Color(r=rgb[0],g=rgb[1],b=rgb[2],a=255))
        for key,value in dict(intensity=1250,attenuation_radius=950,source_width=210,
                              source_height=33,max_draw_distance=4100,
                              max_distance_fade_range=900,volumetric_scattering_intensity=.16).items():
            comp.set_editor_property(key,float(value))
    install_room_lights(editor,actors)


def install_room_lights(editor,actors):
    """Render only local pools of emergency light, with no extra shadow maps."""
    import sys
    sys.path.insert(0,str(PROJECT / "Tools/M04/Warehouse"))
    try:
        import ny_access
        import ny_plan
        fixtures = dict(ny_access.practicals())
        import basin
        from station_geometry import Station
        ground = basin.landscape(Station())
        for name,path in basin.relics.grain_paths(ground).items():
            x,y,z = path[-1]
            fixtures["Basin_"+name] = (ny_plan.basin_world(x,y-103,z+270),
                                        670,635,(255,193,137))
    finally:
        sys.path.pop(0)
    prefix = "GL_Room_"
    existing = {a.get_actor_label():a for a in actors if isinstance(a,ue.PointLight)
                and a.get_actor_label().startswith(prefix) and a.actor_has_tag("GreylineRoomLight")}
    for name,((x,y,z),radius,lumens,rgb) in fixtures.items():
        label = prefix+name
        actor = existing.pop(label,None)
        loc = ue.Vector(y,x,z)
        if not actor:
            actor = editor.spawn_actor_from_class(ue.PointLight,loc)
            actor.set_actor_label(label)
            actor.set_editor_property("tags",["GreylineRoomLight"])
            actor.set_folder_path("Greyline/Room Lights/"+name.split("_")[0])
        light = actor.get_component_by_class(ue.PointLightComponent)
        light.set_mobility(ue.ComponentMobility.MOVABLE)
        actor.set_actor_location(loc,False,True)
        light.set_editor_property("cast_shadows",False)
        light.set_editor_property("intensity_units",ue.LightUnits.LUMENS)
        light.set_editor_property("light_color",ue.Color(r=rgb[0],g=rgb[1],b=rgb[2],a=255))
        for key,value in dict(intensity=lumens,attenuation_radius=radius,source_radius=28,
                              max_draw_distance=2700,max_distance_fade_range=700,
                              indirect_lighting_intensity=0,volumetric_scattering_intensity=0).items():
            light.set_editor_property(key,float(value))
    for old in existing.values():
        editor.destroy_actor(old)
    ue.log(f"ASHFARM_ROOM_LIGHTS {len(fixtures)}")


def install_site_lights(editor,actors,ny_plan):
    # Recessed floodlights below the decks. Short falloffs keep the fields unchanged.
    rigs = (
        # Existing apartment blocks shade the opening crop view. Two warm
        # practicals on the southern windbreak keep the seedlings legible.
        ("NY_FieldWest",(-1570,-1330,589),(-220,80,0),2970,980,255,206,141),
        ("NY_FieldEast",(1350,-1330,589),(500,70,0),2970,910,255,228,174),
        ("ArkCore",(-16150,-5000,615),(-15400,-5000,248),1720,690,145,175,255),
        ("ArkPort",(-13900,-5550,484),(-13800,-4990,295),1240,350,255,128,55),
        ("ArkStarboard",(-14770,-4450,493),(-14800,-5070,240),1090,378,96,218,255),
        ("Meteor", (13030,-12730,260),(12700,-12400,-320),1720,1450,191,108,255),
        ("Relief",(-16610,17310,1740),(-16200,17010,1200),1190,680,246,175,91),
        ("Lift",(-16200,52600,11110),(-16200,53400,10500),1650,1450,255,162,93),
        ("Gate", (1200,16700,1280),(1200,16700,618),1800,960,82,201,255),
    )
    # Recessed working lamps in the two unlit underpasses. The vehicle bore
    # is below street level, clear of the dry bank and the elevated railway.
    circuits={}
    # Pools of broken neon under the two blade signs at Times Square.
    for name,channel,x,r,g,b in (("West","cyan",59.58,87,215,239),("East","amber",84.42,255,121,47)):
        circuits["NY_Times"+name]=channel
        rigs += (("NY_Times"+name,ny_plan.world(x,649.8,7.2),ny_plan.world(x,642.4,.15),
                  1610,2950,r,g,b),)
    for key,(a,b) in ny_plan.TUNNELS.items():
        left,y = ny_plan.metres(a)
        right,_ = ny_plan.metres(b)
        for k,x in enumerate(range(left+34,right-33,9)):
            side = 1 if k%2 else -1
            label="NY_"+key.replace(" ","")+str(k)
            lamp=ny_plan.tunnel_lamp(k)
            if lamp.startswith("fault_"):
                circuits[label]=lamp[6:]
            rigs += ((label,
                      ny_plan.world(x,y+side*3.16,-3.68),ny_plan.world(x,y,-6.7),
                      1090,925,255,184,118),)
    for name,(x,y,z),(u,v,w),radius,lumens,r,g,b in rigs:
        if not name.startswith("NY_"):
            x,y,z = ny_plan.basin_world(x,y,z)
            u,v,w = ny_plan.basin_world(u,v,w)
        label = "GL_Site_" + name
        loc = ue.Vector(y,x,z)
        angle = ue.MathLibrary.find_look_at_rotation(loc,ue.Vector(v,u,w))
        actor = next((a for a in actors if a.get_actor_label()==label), None)
        if not actor:
            actor = editor.spawn_actor_from_class(ue.RectLight,loc,angle)
            actor.set_actor_label(label)
            actor.set_folder_path("Greyline/Basin/Light")
        comp = actor.get_component_by_class(ue.RectLightComponent)
        comp.set_mobility(ue.ComponentMobility.MOVABLE)
        actor.set_actor_location_and_rotation(loc,angle,False,True)
        comp.set_editor_property("intensity_units",ue.LightUnits.LUMENS)
        if name.startswith("NY_"):
            actor.set_folder_path("Greyline/New York/Farm Lights" if name.startswith("NY_Field")
                                  else "Greyline/New York/Tunnel Lights")
            comp.set_editor_property("cast_shadows",False)
            if name in circuits:
                comp.set_light_function_material(load(PACKAGE+"/Materials/M_circuit_"+circuits[name]))
                if name.startswith("NY_Times"):
                    actor.set_folder_path("Greyline/New York/Times Square")
                if circuits[name]=="cyan":
                    r,g,b=93,212,253
                elif circuits[name]=="amber":
                    r,g,b=255,119,60
            else:
                comp.set_light_function_material(None)
        # FColor positional arguments follow the engine's BGR storage.
        # The new neon fixtures must match the RGB of their glass.
        light_color = ue.Color(r=r,g=g,b=b,a=255) if name in circuits else ue.Color(r,g,b,255)
        comp.set_editor_property("light_color",light_color)
        for key,value in dict(intensity=lumens,attenuation_radius=radius,
                              source_width=250,source_height=86,max_draw_distance=7400,
                              max_distance_fade_range=1900,volumetric_scattering_intensity=.6).items():
            comp.set_editor_property(key,float(value))


def tune_light(actors):
    """Set the opening sun direction and the noon lighting baseline for FarmSeason.cpp."""
    for actor in actors:
        comp = actor.root_component
        if actor.get_name()=="DirectionalLight_0":
            actor.set_actor_rotation(ue.Rotator(pitch=-16,yaw=33),False)
            comp.set_editor_property("intensity",6.8)
            comp.set_editor_property("use_temperature",True)
            comp.set_editor_property("temperature",5200.)
            comp.set_editor_property("light_source_angle",1.8)
        elif actor.get_name()=="SkyLight_0":
            comp.set_editor_property("intensity",1.15)
            comp.set_editor_property("light_color",ue.Color(r=226,g=235,b=255,a=255))
        elif actor.get_name()=="SkyAtmosphere_0":
            comp.set_editor_property("mie_scattering_scale",.0047)
            comp.set_editor_property("rayleigh_scattering",ue.LinearColor(.1753,.4096,1.,1.))
            comp.set_editor_property("rayleigh_scattering_scale",.0331)
            comp.set_editor_property("sky_luminance_factor",ue.LinearColor(1.45,3.35,4.6,1.))
        elif actor.get_name()=="ExponentialHeightFog_0":
            if not actor.actor_has_tag("GreylineDust"):
                actor.set_editor_property("tags",[*actor.get_editor_property("tags"),"GreylineDust"])
            actor.set_actor_location(ue.Vector(0,0,15),False,True)
            comp.set_editor_property("fog_density",.065)
            comp.set_editor_property("fog_height_falloff",.25)
            comp.set_editor_property("start_distance",1450.)
            comp.set_editor_property("fog_inscattering_luminance",ue.LinearColor(.53,.36,.27,1))
            comp.set_editor_property("directional_inscattering_luminance",ue.LinearColor(.56,.32,.14,1))
            comp.set_editor_property("directional_inscattering_start_distance",3500.)
            comp.set_editor_property("directional_inscattering_exponent",6.)
            comp.set_editor_property("enable_volumetric_fog",True)
            comp.set_editor_property("volumetric_fog_albedo",ue.Color(r=236,g=211,b=181,a=255))
            comp.set_editor_property("volumetric_fog_scattering_distribution",.42)
            comp.set_editor_property("volumetric_fog_extinction_scale",.65)
        elif actor.get_name()=="PostProcessVolume_2":
            actor.set_editor_property("unbound",True)
            settings = actor.get_editor_property("settings")
            # Fix exposure across the yard, dark doorways and the emissive sky.
            for name,value in dict(
                auto_exposure_min_brightness=0., auto_exposure_max_brightness=0.,
                auto_exposure_bias=.18, bloom_intensity=.14, vignette_intensity=.23,
                color_saturation=ue.Vector4(1.,1.,1.,.82),
                color_contrast=ue.Vector4(1.,1.,1.,1.035),
                color_gain_shadows=ue.Vector4(.96,1.,1.08,1.),
                color_gamma_shadows=ue.Vector4(1.,1.,1.,1.035),
                color_gain_highlights=ue.Vector4(1.035,1.,.95,1.),
            ).items():
                settings.set_editor_property("override_"+name,True)
                settings.set_editor_property(name,value)
            actor.set_editor_property("settings",settings)


def update_look():
    """Leave the warehouse, homestead, collision and gameplay actors in place."""
    world = ue.EditorLoadingAndSavingUtils.load_map(MAIN)
    actors = main_actors()
    names = {"DirectionalLight_0","SkyLight_0","SkyAtmosphere_0",
             "ExponentialHeightFog_0","PostProcessVolume_2"}
    missing = names.difference(a.get_name() for a in actors)
    if not world or missing:
        raise RuntimeError("Missing Main environment actors: " + str(sorted(missing)))
    original = farm_snapshot(actors)
    tune_light(actors)
    palette = basin_spec()["materials"]
    textures = texture_assets({k:palette[k] for k in ("alluvium","gravel")}, reuse=True)
    for key in ("alluvium","sidereal"):
        make_material(key,palette[key],textures)
    if not ue.EditorLoadingAndSavingUtils.save_map(world, MAIN):
        raise RuntimeError("Saving Main failed")
    if not ue.EditorLoadingAndSavingUtils.load_map(MAIN) or farm_snapshot(main_actors()) != original:
        raise RuntimeError("Main farm references changed after updating the environment")
    ue.log("ASHFARM_LOOK_READY")


def run():
    if os.environ.get("ASHFARM_LOOK_ONLY") == "1":
        update_look()
        return
    if os.environ.get("ASHFARM_STATION_MAP_ONLY") == "1":
        install_on_main(load(BP_PATH))
        ue.log("ASHFARM_GREYLINE_MAP_READY")
        return
    spec = json.loads((ART / "Export" / "station.json").read_text(encoding="utf-8-sig"))
    if spec["units"] != "cm" or not spec["groups"]:
        raise ValueError("The station manifest must contain centimetre assets")
    for folder in [PACKAGE, PACKAGE + "/Meshes", PACKAGE + "/Materials", PACKAGE + "/Textures"]:
        LIB.make_directory(folder)
    if os.environ.get("ASHFARM_STATION_LAYOUT_ONLY") == "1":
        meshes = {g["name"]: load(PACKAGE + "/Meshes/SM_" + g["name"]) for g in spec["groups"]}
        install_on_main(create_blueprint(spec, meshes))
        ue.log("ASHFARM_GREYLINE_LAYOUT_READY meshes=%d" % len(meshes))
        return
    basin = basin_spec() if (os.environ.get("ASHFARM_INTERIOR_ONLY") != "1" and
                             (ART / "Basin" / "basin.json").is_file()) else {}
    palette = {**spec["materials"], **basin.get("materials",{})}
    if "windblown" in palette:
        for key in ("tarmac","floor","old_paint","paper"):
            palette["spall_"+key]=palette[key]
    for channel in ("amber","warm","cyan"):
        if "fault_"+channel in palette:
            palette["circuit_"+channel]=palette["fault_"+channel]
    parts = set(os.environ.get("ASHFARM_STATION_PARTS","").split())
    textures = texture_assets(palette, reuse=bool(parts))
    materials = {}
    refresh = set(os.environ.get("ASHFARM_REFRESH_MATERIALS", "").split())
    for key,mat in palette.items():
        path = PACKAGE + "/Materials/M_" + key
        if parts and key not in refresh and LIB.does_asset_exist(path):
            materials[key] = load(path)
        else:
            materials[key] = make_material(key,mat,textures)
    def importing(g):
        return not parts or g["name"] in parts or not LIB.does_asset_exist(PACKAGE + "/Meshes/SM_" + g["name"])
    meshes = import_meshes([g for g in spec["groups"] if importing(g)], materials, smooth=True)
    for group in spec["groups"]:
        if group["name"] not in meshes:
            meshes[group["name"]] = load(PACKAGE + "/Meshes/SM_" + group["name"])
    if basin:
        import_meshes([g for g in basin["groups"] if importing(g)], materials, scenery=True)
    if os.environ.get("ASHFARM_STATION_ASSETS_ONLY") != "1":
        if parts and not parts.intersection(meshes):
            install_on_main(load(BP_PATH))
        else:
            install_on_main(create_blueprint(spec, meshes))
    ue.log("ASHFARM_GREYLINE_READY meshes=%d materials=%d textures=%d" %
           (len(meshes), len(materials), len(textures)))


if __name__ == "__main__":
    run()
