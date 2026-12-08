"""Import the locally derived KimLastTrain.glb without overwriting the NPC asset."""
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
root = "/Game/Characters/SketchCast/KimStyle"
target = root + "/SK_KimLastTrain"
library = u.EditorAssetLibrary
original = library.load_asset("/Game/Characters/SketchCast/M01/Source_f215d38dbd1e/M01/SkeletalMeshes/M01")
if not original or not original.get_editor_property("skeleton"):
    raise RuntimeError("The prepared, credited M01 rig is required")
if library.does_asset_exist(target):
    u.log('RAIN_KIM_NIGHTSHIFT_IMPORT PASS already installed ' + target)
else:
    task = u.AssetImportTask()
    task.filename = str(project / "Saved/KimStyle/KimLastTrain.glb")
    task.destination_path = root + "/LastTrain"
    task.automated = True
    task.replace_existing = True
    task.save = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assets = [obj for obj in task.get_objects() if isinstance(obj,u.SkeletalMesh)]
    if not assets:
        assets = [library.load_asset(path) for path in library.list_assets(root, True, False)]
        assets = [a for a in assets if isinstance(a,u.SkeletalMesh) and a.get_name()=="KimLastTrain"]
    if len(assets)!=1:
        raise RuntimeError(f"Expected a single imported player mesh, got {len(assets)}")
    mesh = assets[0]
    if not mesh.get_editor_property("skeleton"):
        raise RuntimeError("Imported mesh did not retain a skeleton")
    if not library.save_loaded_asset(mesh, False):
        raise RuntimeError("Could not save the player look")
    if mesh.get_path_name().split(".")[0]!=target and not library.rename_asset(mesh.get_path_name(),target):
        raise RuntimeError("Could not move the player mesh to its runtime path")
    if not library.does_asset_exist(target):
        raise RuntimeError("Runtime style asset missing")
    u.log("RAIN_KIM_NIGHTSHIFT_IMPORT PASS " + target)
