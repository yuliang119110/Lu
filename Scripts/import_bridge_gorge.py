"""Incremental FBX/texture import for the stone, water and particle set. No actor changes."""
import unreal as u,json
from pathlib import Path
assert not u.EditorLevelLibrary.get_pie_worlds(False)
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=proj/'ImportAssets/Gorge'
dest='/Game/Art/Gorge'
lib=u.EditorAssetLibrary
if not lib.does_directory_exist(dest):lib.make_directory(dest)
tools=u.AssetToolsHelpers.get_asset_tools()
tasks=[]
u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
for name in sorted(src.glob('*')):
    if name.suffix not in ('.fbx','.png'):continue
    if globals().get('gorge_only') and name.stem not in gorge_only:continue
    t=u.AssetImportTask()
    t.filename=str(name)
    t.destination_name=name.stem
    t.destination_path=dest
    t.automated=t.save=t.replace_existing=True
    if name.suffix=='.fbx':
        opts=u.FbxImportUI()
        opts.automated_import_should_detect_type=False
        opts.original_import_type=opts.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH
        opts.import_mesh=True
        opts.import_as_skeletal=opts.import_textures=opts.import_materials=False
        data=opts.static_mesh_import_data
        data.combine_meshes=data.convert_scene=data.convert_scene_unit=True
        data.auto_generate_collision=data.generate_lightmap_u_vs=False
        data.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        t.options=opts
    tasks.append(t)
tools.import_asset_tasks(tasks)
report={}
for t in tasks:
    name=Path(t.filename).stem
    m=lib.load_asset(dest+'/'+name)
    assert m,name
    if name.startswith('SM_'):
        b=m.get_bounds()
        report[name]=[[round(a,3) for a in (v.x,v.y,v.z)] for v in [b.origin,b.box_extent]]
    else:
        report[name]=[m.blueprint_get_size_x(),m.blueprint_get_size_y()]
        if name in ('T_Blaze','T_Vapour'):
            m.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
            m.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
            lib.save_loaded_asset(m,False)
track=proj.parents[1]/'models/previews/finish14/gorge/import.json'
old=json.loads(track.read_text()) if track.exists() else {}
track.write_text(json.dumps(dict(old,**report),indent=2))
if 'SM_Rapids' in report:
    assert abs(report['SM_Rapids'][0][0]-5080)<1 and abs(report['SM_Rapids'][0][2]+3180)<3,report
__result__=json.dumps(report)
