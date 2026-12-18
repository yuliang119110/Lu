"""增量导入 抓索、低伏、撑板、全身包扎和起身跑步动作，保留旧版动作。"""
import unreal as u
from pathlib import Path
assert not u.EditorLevelLibrary.get_pie_worlds(False)
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
imported={}
durations={'Anim_BridgeCrawl':60,'Anim_BridgeBrace':60,'Anim_BridgePlant':2,'Anim_BridgeDress':121,'Anim_BridgeDeck':182,'Anim_BridgeJump':72}
for name in globals().get('bridge_clips',durations):
    file=proj/'ImportAssets/Characters'/(name+'.fbx')
    assert file.exists(),file
    skeleton=lib.load_asset('/Game/Art/Characters/SK_RedArmySoldier').skeleton
    task=u.AssetImportTask()
    task.filename=str(file)
    task.destination_name=file.stem
    task.destination_path='/Game/Art/Characters'
    task.replace_existing=task.save=task.automated=True
    opts=u.FbxImportUI()
    opts.automated_import_should_detect_type=False
    opts.original_import_type=opts.mesh_type_to_import=u.FBXImportType.FBXIT_ANIMATION
    opts.import_mesh=opts.import_as_skeletal=opts.import_materials=opts.import_textures=False
    opts.import_animations=True
    opts.skeleton=skeleton
    opts.anim_sequence_import_data.convert_scene=opts.anim_sequence_import_data.convert_scene_unit=True
    task.options=opts
    tools.import_asset_tasks([task])
    clip=lib.load_asset('/Game/Art/Characters/'+file.stem)
    assert clip and abs(clip.get_play_length()-durations[name]/30)<.01
    lib.save_loaded_asset(skeleton)
    imported[clip.get_path_name()]=clip.get_play_length()
__result__=str(imported)
