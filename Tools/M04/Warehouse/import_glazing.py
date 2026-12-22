"""Install the reusable parts without saving Main. Set ASHFARM_GLAZING_REUSE=1
to update just the facade mask and instancing flags on an existing install.
"""
import json
import os
from pathlib import Path
import sys
import unreal as ue

sys.path.insert(0,str(Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/"Tools/M04/Warehouse"))
try:
    import import_station as imp
finally:
    sys.path.pop(0)


def finish(name,alpha,colour,dust_map=None):
    folder = imp.PACKAGE+"/Materials"
    path = folder+"/"+name
    mat = (imp.load(path) if imp.LIB.does_asset_exist(path) else
           imp.TOOLS.create_asset(name,folder,ue.Material,ue.MaterialFactoryNew()))
    lib=imp.MAT
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode",ue.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided",False)
    mat.set_editor_property("used_with_instanced_static_meshes",True)
    mat.set_editor_property("translucency_lighting_mode",ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    def node(cls,x,y,**props):
        obj=lib.create_material_expression(mat,cls,x,y)
        for k,v in props.items():
            obj.set_editor_property(k,v)
        return obj
    def wire(src,dst,pin=""):
        op,output=src if isinstance(src,tuple) else (src,"")
        if not lib.connect_material_expressions(op,output,dst,pin):
            raise RuntimeError(f"{name} input failed at {dst}.{pin}")
    def out(expr,key):
        if not lib.connect_material_property(expr,"",getattr(ue.MaterialProperty,"MP_"+key)):
            raise RuntimeError(name+"/"+key)
    def pair(op,a,b,x,y):
        obj=node(op,x,y)
        wire(a,obj,"A")
        if isinstance(b,(float,int)):
            obj.set_editor_property("const_b",float(b))
        else:
            wire(b,obj,"B")
        return obj
    def scalar(v,x,y):
        return node(ue.MaterialExpressionConstant,x,y,r=v)
    def vector(rgb,x,y):
        return node(ue.MaterialExpressionConstant3Vector,x,y,constant=ue.LinearColor(*rgb,1))
    def clamp(a,x,y):
        op=node(ue.MaterialExpressionSaturate,x,y)
        wire(a,op)
        return op
    def channel(a,c,x,y):
        op=node(ue.MaterialExpressionComponentMask,x,y,r=c=="r",g=c=="g",b=c=="b",a=False)
        wire(a,op)
        return op
    def mix(a,b,t,x,y):
        op=node(ue.MaterialExpressionLinearInterpolate,x,y)
        wire(a,op,"A")
        wire(b,op,"B")
        wire(t,op,"Alpha")
        return op
    add=ue.MaterialExpressionAdd
    mul=ue.MaterialExpressionMultiply

    if alpha:
        shard=name=="M_WindowShard"
        # Shift the lit tint from ground to sky using the reflected sight
        # line. Local lights still supply the actual per-pixel highlights.
        reflection=node(ue.MaterialExpressionReflectionVectorWS,-2220,-640)
        height=channel(reflection,"b",-2010,-640)
        horizon=pair(add,pair(mul,height,1.8,-1810,-640),.43,-1620,-640)
        sky=clamp(horizon,-1420,-640)
        light=pair(add,pair(mul,sky,.8,-1230,-640),.60,-1040,-640)
        base=pair(mul,vector(colour,-1040,-455),light,-810,-540)
        if shard:
            # The broken edge and the spinning flakes share this material.
            # Their fresh cut faces are smooth and carry no gasket dirt.
            opacity=scalar(alpha,-800,445)
            rough=scalar(.087,-300,-120)
        else:
            # Use the existing station dust scan twice. UVs travel with the
            # swinging doors. Offset each light so clean patches don't repeat
            # in the same corner down a whole street of identical frames.
            seed=node(ue.MaterialExpressionPerInstanceRandom,-3080,-125)
            sampler=(ue.MaterialSamplerType.SAMPLERTYPE_COLOR if dust_map.get_editor_property("srgb")
                     else ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            def dust(u,v,y):
                coord=node(ue.MaterialExpressionTextureCoordinate,-3080,y,u_tiling=u,v_tiling=v)
                uv=pair(add,coord,seed,-2850,y)
                tex=node(ue.MaterialExpressionTextureSample,-2630,y,texture=dust_map,sampler_type=sampler)
                wire(uv,tex,"UVs")
                return tex,"R"
            film=pair(mul,dust(.58,.71,-370),4.25,-2340,-305)
            runs=pair(mul,dust(1.86,.23,-15),3.25,-2340,45)
            density=pair(add,pair(add,film,runs,-2130,-75),-1.23,-1920,-75)

            # u(1-u)v(1-v) vanishes along every edge. Keep the extra haze
            # near the glazing beads and let the centre show the room beyond.
            uv=node(ue.MaterialExpressionTextureCoordinate,-3090,350)
            inv=node(ue.MaterialExpressionOneMinus,-2860,495)
            wire(uv,inv)
            ends=pair(mul,uv,inv,-2650,375)
            span=pair(mul,channel(ends,"r",-2440,305),channel(ends,"g",-2440,460),-2240,370)
            rim=clamp(pair(add,pair(mul,span,-70.,-2050,370),1.,-1870,370),-1680,370)
            mask=clamp(pair(add,density,pair(mul,rim,.52,-1490,370),-1280,45),-1100,45)
            tint=pair(mul,vector((.146,.102,.071),-1070,-255),mask,-810,-255)
            base=pair(add,base,tint,-530,-440)
            rough=pair(add,pair(mul,mask,.225,-800,-90),.125,-560,-90)
            opacity=pair(add,pair(mul,mask,.19,-955,335),alpha,-740,335)
        out(base,"BASE_COLOR")
        out(rough,"ROUGHNESS")
        out(scalar(.78 if shard else .61,-285,-220),"SPECULAR")
        edge=node(ue.MaterialExpressionFresnel,-710,680,exponent=1.65 if shard else 2.15)
        out(mix(opacity,scalar(.89 if shard else .82,-740,540),edge,-320,398),"OPACITY")
        # A faint glint only on the exposed cut. Clear and smoked panes
        # have no emission, so a dark street stays dark at night.
        if shard:
            glint=pair(add,pair(mul,edge,.38,-635,820),.042,-459,825)
            out(pair(mul,vector(colour,-465,1000),glint,-230,837),"EMISSIVE_COLOR")
    else:
        out(scalar(0,-210,160),"OPACITY")
    lib.recompile_material(mat)
    imp.save(mat)
    return mat


def refresh_glass():
    """Rebuild the four existing pane materials. No meshes or frame slots."""
    dust=imp.load(imp.PACKAGE+"/Textures/T_dirt_aerial_03_color")
    glass=finish("M_WindowGlass",.254,(.22,.34,.405),dust)
    finish("M_WindowSmoke",.425,(.098,.16,.204),dust)
    finish("M_WindowShard",.585,(.345,.484,.568))
    finish("M_WindowVacant",0,(0,0,0))
    ue.log("GLAZING_GLASS_PASS 4 finishes")
    return glass


def frame_steps(mesh):
    """Import hand-built LODs, retaining LOD0 and its three finishes."""
    ed=ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem) or ue.get_default_object(ue.StaticMeshEditorSubsystem)
    slot=mesh.get_material_index("steel")
    if slot<0:
        raise RuntimeError("Sash frame has no steel slot")
    ue.SystemLibrary.execute_console_command(None,"Interchange.FeatureFlags.Import.FBX 0")
    for level in (1,2):
        source=imp.ART/"Glazing"/f"SashStep{level}.fbx"
        if ed.import_lod(mesh,level,str(source))!=level:
            raise RuntimeError(f"Unable to import {source}")
        ed.set_lod_material_slot(mesh,slot,level,0)
    if not ed.set_lod_screen_sizes(mesh,[1.,.132,.053]):
        raise RuntimeError("Manual sash screen sizes failed")
    ue.log("GLAZING_LOD "+str(list(ed.get_lod_screen_sizes(mesh))))
    imp.save(mesh)


def main():
    palette = json.loads((imp.ART/"Architecture/architecture.json").read_text(encoding="utf-8"))["materials"]
    maps = imp.texture_assets({"sash": palette["sash"]}, reuse=True)
    imp.make_material("sash", palette["sash"], maps)
    materials={}
    for name in ("rubber","steel","zinc"):
        mat=imp.load(imp.PACKAGE+"/Materials/M_"+name)
        if not mat.get_editor_property("used_with_instanced_static_meshes"):
            mat.set_editor_property("used_with_instanced_static_meshes",True)
            imp.MAT.recompile_material(mat)
            imp.save(mat)
        materials[name]=mat
    if os.environ.get("ASHFARM_GLAZING_REUSE")=="1":
        ue.log("GLAZING_MASK_READY")
        return
    materials["glass"]=refresh_glass()
    groups=[dict(name=name,file=name+".fbx",motion=True) for name in
            ("SashFrame","PeakFrame","PeakLite","GlassFlake","GlassEdge")]
    imported=imp.import_meshes(groups,materials,scenery=True,source=imp.ART/"Glazing",folder="/Game/0_/Glazing")
    frame_steps(imported["SashFrame"])
    for key,mesh in imported.items():
        ue.log("GLAZING_PART "+key+" "+str(mesh.get_bounds().box_extent))
    ue.log("GLAZING_READY")


if __name__=="__main__":
    main()
