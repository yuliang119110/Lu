"""Shoe-only update for the shared full-body avatar. Test the staged copy in PIE before install."""
import unreal as u,hashlib,json
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
evidence=root.parents[1]/'models/previews/finish14/fabric'
lib=u.EditorAssetLibrary
ed=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
mode=globals().get('shoe_mode','trial')
assert mode in ('trial','install','verify')
assert not u.EditorLevelLibrary.get_pie_worlds(False)
assert not u.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not u.EditorLoadingAndSavingUtils.get_dirty_content_packages()
production='/Game/Art/Characters/SK_RedArmySoldier'
trial='/Game/Developers/BridgeReview/SK_MarchTrial'
asset=trial if mode=='trial' else production
source=(evidence/'march' if mode=='trial' else root/'ImportAssets/Characters')/'SK_RedArmySoldier.fbx'
digest=hashlib.sha256(source.read_bytes()).hexdigest()
assert digest==json.loads((evidence/'export.json').read_text())['sha256']
probes=json.loads((evidence/'motion.json').read_text())
assert len(probes)==964
for row in probes:
    for key in ('l','r'):
        result=row[key]
        assert not result['skin'] and not result['rail'] and min(result['anchors'])>0
        if row['clip']!='crawl':assert min(result['low'],result['strap_low'])>0
old=lib.load_asset(production)
rig=old.skeleton
bounds=old.get_bounds().box_extent
expected={str(m.material_slot_name):m.material_interface for m in old.materials}
expected['straw']=lib.load_asset('/Game/Art/Uniform/M_MarchBraid')
assert len(expected)==9 and all(expected.values())
if mode=='install':
    proof=json.loads((evidence/'import_trial.json').read_text())
    assert proof['sha256']==digest
if mode!='verify':
    u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    opt=u.FbxImportUI()
    opt.automated_import_should_detect_type=False
    opt.mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH
    opt.import_mesh=opt.import_as_skeletal=True
    opt.import_animations=opt.import_textures=opt.import_materials=opt.create_physics_asset=False
    opt.skeleton=rig
    info=opt.skeletal_mesh_import_data
    info.convert_scene=info.convert_scene_unit=True
    info.set_editor_property('update_skeleton_reference_pose',False)
    info.set_editor_property('use_t0_as_ref_pose',False)
    info.import_uniform_scale=1.
    job=u.AssetImportTask()
    job.filename=str(source)
    job.destination_path,job.destination_name=asset.rsplit('/',1)
    job.replace_existing=job.automated=True
    job.save=False
    job.options=opt
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([job])
    assert any(m.get_path_name().split('.')[0]==asset for m in job.get_objects()),list(job.imported_object_paths)
model=lib.load_asset(asset)
assert model and model.skeleton==rig,asset
assert (model.get_bounds().box_extent-bounds).length()<.05,(bounds,model.get_bounds().box_extent)
slots=list(model.get_editor_property('materials'))
assert set(str(m.material_slot_name)for m in slots)==set(expected)
if mode!='verify':
    for k in slots:k.material_interface=expected[str(k.material_slot_name)]
    model.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(model,False)
loaded={str(m.material_slot_name):m.material_interface.get_name() for m in model.materials}
assert loaded=={k:m.get_name() for k,m in expected.items()},loaded
verts=ed.get_num_verts(model,0)
assert 48000<=verts<50000,verts
record=dict(asset=model.get_path_name(),sha256=digest,vertices=verts,slots=loaded,skeleton=rig.get_path_name(),
            dimensions=[float(getattr(model.get_bounds().box_extent,k)) for k in 'xyz'],
            dirty=[p.get_path_name() for p in u.EditorLoadingAndSavingUtils.get_dirty_content_packages()])
if mode=='install':assert record['vertices']==proof['vertices']
(evidence/f'import_{mode}.json').write_text(json.dumps(record,indent=2))
__result__=json.dumps(record)
