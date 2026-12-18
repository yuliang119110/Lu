import unreal as u
from pathlib import Path
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
scripts=proj/'Scripts'
assert not u.EditorLevelLibrary.get_pie_worlds(False)
u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
exec((scripts/'shade_bridge.py').read_text().split('skin=shade(')[0])
t=u.AssetImportTask()
t.filename=str(proj/'ImportAssets/BridgeHands/SM_BridgeSupplies.fbx')
t.destination_path=dest.rstrip('/')
t.destination_name='SM_BridgeSupplies'
t.replace_existing=t.save=t.automated=True
opts=u.FbxImportUI()
opts.automated_import_should_detect_type=False
opts.original_import_type=opts.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH
opts.import_mesh=opts.static_mesh_import_data.combine_meshes=True
opts.import_animations=opts.import_textures=opts.import_materials=opts.import_as_skeletal=False
opts.static_mesh_import_data.auto_generate_collision=False
opts.static_mesh_import_data.convert_scene=opts.static_mesh_import_data.convert_scene_unit=True
t.options=opts
tools.import_asset_tasks([t])
mesh=lib.load_asset(dest+t.destination_name)
mats={'Metal':u.load_asset('/Game/Materials/MI_WroughtIronChain'),'Patch':u.load_asset(dest+'M_Gauze')}
for name,color in [('Canvas',(.72,.51,.28)),('Webbing',(.25,.15,.09))]:
    mats[name]=shade(name,'/Game/Art/Props/T_ClothFabric_BC','/Game/Art/Props/T_ClothFabric_N',color,.78,5.,.27)
for i,m in enumerate(mesh.static_materials):mesh.set_material(i,mats[str(m.material_slot_name)])
lib.save_loaded_asset(mesh,False)
__result__=str(mesh.get_bounds().box_extent)
