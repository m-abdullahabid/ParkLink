"""Create the ParkLink building materials in /Game/ParkLink/Materials.

M_PL_Surface: master material with subtle world-space noise (concrete/asphalt look):
  ColorA, ColorB (vectors), NoiseScale, Roughness, Metallic (scalars)
Instances: asphalt floor, concrete walls/columns/ceiling, white and yellow road paint, hazard black, curb.

Run headless (from the ParkLink_Demo folder), editor closed:
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "%CD%/ParkLink_Demo.uproject" \
      -run=pythonscript -script="%CD%/Scripts/create_parklink_materials.py" -unattended -nosplash
Re-running keeps existing material graphs (delete an asset to rebuild it) and re-applies instance values.
"""
import unreal

FOLDER = "/Game/ParkLink/Materials"
MASTER = "M_PL_Surface"

mel = unreal.MaterialEditingLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg: str) -> None:
    unreal.log(f"[ParkLink] {msg}")


def get_or_create(name: str, cls, factory):
    path = f"{FOLDER}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    return assets.create_asset(name, FOLDER, cls, factory)


def build_master() -> unreal.Material:
    path = f"{FOLDER}/{MASTER}"
    if eal.does_asset_exist(path):
        log(f"Master exists, keeping its graph: {path}")
        return eal.load_asset(path)
    mat = assets.create_asset(MASTER, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    color_a = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, -200)
    color_a.set_editor_property("parameter_name", "ColorA")
    color_a.set_editor_property("default_value", unreal.LinearColor(0.2, 0.2, 0.2, 1))
    color_b = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, 0)
    color_b.set_editor_property("parameter_name", "ColorB")
    color_b.set_editor_property("default_value", unreal.LinearColor(0.3, 0.3, 0.3, 1))

    world = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1300, 250)
    scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1300, 400)
    scale.set_editor_property("parameter_name", "NoiseScale")
    scale.set_editor_property("default_value", 0.01)
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1100, 300)
    mel.connect_material_expressions(world, "", mul, "A")
    mel.connect_material_expressions(scale, "", mul, "B")

    noise = mel.create_material_expression(mat, unreal.MaterialExpressionNoise, -900, 300)
    noise.set_editor_property("scale", 1.0)
    noise.set_editor_property("levels", 4)
    noise.set_editor_property("output_min", 0.0)
    noise.set_editor_property("output_max", 1.0)
    mel.connect_material_expressions(mul, "", noise, "Position")

    lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -500, 0)
    mel.connect_material_expressions(color_a, "", lerp, "A")
    mel.connect_material_expressions(color_b, "", lerp, "B")
    mel.connect_material_expressions(noise, "", lerp, "Alpha")
    mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 250)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.85)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 400)
    metal.set_editor_property("parameter_name", "Metallic")
    metal.set_editor_property("default_value", 0.0)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log(f"Master {FOLDER}/{MASTER}")
    return mat


def make_instance(master, name, a, b, noise_scale, roughness, metallic=0.0):
    mi = get_or_create(name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_vector_parameter_value(mi, "ColorA", unreal.LinearColor(*a, 1.0))
    mel.set_material_instance_vector_parameter_value(mi, "ColorB", unreal.LinearColor(*b, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "NoiseScale", noise_scale)
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", roughness)
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metallic)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    log(f"Instance {name}")


def main() -> None:
    if not eal.does_directory_exist(FOLDER):
        eal.make_directory(FOLDER)
    master = build_master()
    #                      name                ColorA                 ColorB                 noise   rough
    make_instance(master, "MI_PL_Asphalt",     (0.035, 0.037, 0.04),  (0.075, 0.075, 0.08),  0.035,  0.9)
    make_instance(master, "MI_PL_Concrete",    (0.33, 0.32, 0.30),    (0.45, 0.44, 0.42),    0.006,  0.92)
    make_instance(master, "MI_PL_ConcreteDark",(0.16, 0.16, 0.16),    (0.24, 0.24, 0.23),    0.01,   0.9)
    make_instance(master, "MI_PL_Ceiling",     (0.42, 0.42, 0.41),    (0.52, 0.52, 0.5),     0.004,  0.95)
    make_instance(master, "MI_PL_PaintWhite",  (0.62, 0.62, 0.6),     (0.8, 0.8, 0.78),      0.05,   0.6)
    make_instance(master, "MI_PL_PaintYellow", (0.65, 0.42, 0.02),    (0.85, 0.6, 0.04),     0.05,   0.55)
    make_instance(master, "MI_PL_HazardBlack", (0.015, 0.015, 0.015), (0.03, 0.03, 0.03),    0.05,   0.6)
    make_instance(master, "MI_PL_Metal",       (0.55, 0.56, 0.58),    (0.62, 0.63, 0.65),    0.02,   0.35, 1.0)
    build_glow_translucent()
    build_glow()
    # The building is made of instanced meshes: every material used there needs this flag, or the game
    # (not the editor) silently swaps in the default material.
    for name in (MASTER, "M_PL_GlowTranslucent", "M_PL_Glow"):
        ensure_instanced_usage(f"{FOLDER}/{name}")


def ensure_instanced_usage(path: str) -> None:
    mat = eal.load_asset(path)
    if mat is None:
        return
    if not mat.get_editor_property("used_with_instanced_static_meshes"):
        mat.set_editor_property("used_with_instanced_static_meshes", True)
        mel.recompile_material(mat)
        eal.save_loaded_asset(mat)
        log(f"Enabled instanced-mesh usage on {path}")


def build_glow() -> None:
    """M_PL_Glow: unlit opaque emissive (light fixtures, route dashes). Params: Color, Intensity."""
    name = "M_PL_Glow"
    if eal.does_asset_exist(f"{FOLDER}/{name}"):
        return
    mat = assets.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -800, -100)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.95, 0.85, 1))
    intensity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -800, 100)
    intensity.set_editor_property("parameter_name", "Intensity")
    intensity.set_editor_property("default_value", 3.0)
    emissive = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 0)
    mel.connect_material_expressions(color, "", emissive, "A")
    mel.connect_material_expressions(intensity, "", emissive, "B")
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log(f"Material {FOLDER}/{name}")


def build_glow_translucent() -> None:
    """M_PL_GlowTranslucent: unlit, translucent, rim-lit glow (alarm pulse sphere, route markers).
    Params: Color (vector), Intensity, Opacity (scalars)."""
    name = "M_PL_GlowTranslucent"
    if eal.does_asset_exist(f"{FOLDER}/{name}"):
        log(f"Material exists, keeping it: {FOLDER}/{name}")
        return
    mat = assets.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -800, -100)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.05, 0.03, 1))
    intensity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -800, 100)
    intensity.set_editor_property("parameter_name", "Intensity")
    intensity.set_editor_property("default_value", 6.0)
    emissive = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 0)
    mel.connect_material_expressions(color, "", emissive, "A")
    mel.connect_material_expressions(intensity, "", emissive, "B")
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    fresnel = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -800, 300)
    fresnel.set_editor_property("exponent", 2.0)
    fresnel.set_editor_property("base_reflect_fraction", 0.15)
    opacity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -800, 450)
    opacity.set_editor_property("parameter_name", "Opacity")
    opacity.set_editor_property("default_value", 0.6)
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 350)
    mel.connect_material_expressions(fresnel, "", mul, "A")
    mel.connect_material_expressions(opacity, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_OPACITY)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log(f"Material {FOLDER}/{name}")


main()
