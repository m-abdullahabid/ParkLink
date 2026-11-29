"""Create /Game/ParkLink/Maps/Lvl_ParkLink: lighting + a built ParkLink layout + ParkLink game mode.

Run headless (from the ParkLink_Demo folder):
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ParkLink_Demo.uproject \
      -run=pythonscript -script="Scripts/create_parklink_level.py" -unattended -nosplash
Or inside the editor: Tools > Execute Python Script.
Re-running overwrites the level.
"""
import unreal

LEVEL_PATH = "/Game/ParkLink/Maps/Lvl_ParkLink"
TEMPLATE = "/Engine/Maps/Templates/Template_Default"


def log(msg: str) -> None:
    unreal.log(f"[ParkLink] {msg}")


def main() -> None:
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    world = unreal.EditorLoadingAndSavingUtils.new_map_from_template(TEMPLATE, False)
    if world is None:
        raise RuntimeError(f"Could not create a map from {TEMPLATE}")
    log(f"New map from {TEMPLATE}")

    # The template floor would z-fight with our floor slabs.
    for actor in actor_sub.get_all_level_actors():
        if isinstance(actor, unreal.StaticMeshActor) and "floor" in actor.get_actor_label().lower():
            log(f"Removing template actor {actor.get_actor_label()}")
            actor_sub.destroy_actor(actor)

    # Slightly darker exposure so asphalt reads as dark and the white markings pop.
    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_actor_label("ParkLinkPostProcess")
    ppv.set_editor_property("unbound", True)
    settings = ppv.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", -0.7)
    ppv.set_editor_property("settings", settings)

    builder = actor_sub.spawn_actor_from_class(unreal.ParkLinkLayoutBuilder, unreal.Vector(0, 0, 0))
    builder.set_actor_label("ParkLinkLayoutBuilder")
    builder.build_layout()
    log("Layout built")

    world = unreal.EditorLevelLibrary.get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.ParkLinkGameMode)

    if not unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL_PATH):
        raise RuntimeError(f"Could not save {LEVEL_PATH}")
    log(f"Saved {LEVEL_PATH}")


main()
