"""Create the ParkLink building materials in /Game/ParkLink/Materials.

M_PL_Surface: master material with subtle world-space noise (concrete/asphalt look):
  ColorA, ColorB (vectors), NoiseScale, Roughness, Metallic (scalars)
Instances: asphalt floor, concrete walls/columns/ceiling, white and yellow road paint, hazard black, curb.

Run headless (from the ParkLink_Demo folder), editor closed:
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "%CD%/ParkLink_Demo.uproject" \
      -run=pythonscript -script="%CD%/Scripts/create_parklink_materials.py" -unattended -nosplash
Re-running overwrites the parameter values (safe).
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
    mat = get_or_create(MASTER, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)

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


main()
