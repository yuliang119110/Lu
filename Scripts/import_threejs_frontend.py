"""Import the Three.js front-end artwork into /Game/UI."""
import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
SOURCE_DIR = os.path.join(PROJECT_DIR, "ImportAssets", "UI")
DESTINATION = "/Game/UI"
ASSETS = (
    "T_CrossingMenu.jpg",
    "T_BridgeTitle.png",
    "T_BrushButton.png",
    "T_BattleMap.jpg",
)

tools = unreal.AssetToolsHelpers.get_asset_tools()
tasks = []
for filename in ASSETS:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(SOURCE_DIR, filename))
    task.set_editor_property("destination_path", DESTINATION)
    task.set_editor_property("destination_name", os.path.splitext(filename)[0])
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tasks.append(task)

tools.import_asset_tasks(tasks)
for task in tasks:
    imported = task.get_editor_property("imported_object_paths")
    if not imported:
        raise RuntimeError("Texture import failed: " + task.get_editor_property("filename"))
    asset = unreal.EditorAssetLibrary.load_asset(imported[0])
    if asset:
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
    unreal.log("Imported front-end texture: " + imported[0])

unreal.log("Three.js front-end textures are ready in /Game/UI")
