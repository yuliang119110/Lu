"""Add concentric, closed, hand-authored LOD rings without rebuilding the nearest one."""
from pathlib import Path
import unreal as u,json,hashlib
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
lib=u.EditorAssetLibrary
ed=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
source='/Game/Art/Chains/SM_ChainLink'
trial='/Game/Developers/BridgeReview/SM_LinkTrial'
out=proj.parents[1]/'models/previews/finish14'
mode=globals().get('link_mode','trial')
assert mode in ('trial','install','verify')
assert not u.EditorLevelLibrary.get_pie_worlds(False)
assert not u.EditorLoadingAndSavingUtils.get_dirty_map_packages()
shape=[768,224,80,48]
thresholds=[1.,.045,.014,.0055]
def data(mesh,k):
    md=mesh.get_static_mesh_description(k)
    vertices=[]
    for i in range(md.get_vertex_count()):
        key=u.VertexID(i)
        assert md.is_vertex_valid(key)
        p=md.get_vertex_position(key)
        vertices.append(tuple(round(a,5)for a in (p.x,p.y,p.z)))
    extent=[round(max(axis)-min(axis),4) for axis in zip(*vertices)]
    centre=[round((max(axis)+min(axis))*.5,4)for axis in zip(*vertices)]
    assert max(abs(a)for a in centre)<.001,(k,centre)
    assert all(abs(a-b)<.002 for a,b in zip(extent,[2.5,9.,16.2])),(k,extent)
    n=mesh.get_num_triangles(k)
    assert n==shape[k] and mesh.get_num_sections(k)==1,(k,n)
    assert ed.get_lod_material_slot(mesh,k,0)==0
    return dict(triangles=n,vertices=len(vertices),extent=extent,centre=centre,positions=hashlib.sha256(repr(vertices).encode()).hexdigest())
original=u.load_asset(source)
before=data(original,0)
if mode=='trial':
    mesh=lib.load_asset(trial) if lib.does_asset_exist(trial) else lib.duplicate_asset(source,trial)
else:mesh=original
if mode!='verify':
    assert not u.EditorLoadingAndSavingUtils.get_dirty_content_packages() or mode=='trial'
    u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    for k in range(1,4):
        path=proj/f'ImportAssets/Chains/SM_ChainLink_LOD{k}.fbx'
        assert path.is_file()
        assert ed.import_lod(mesh,k,str(path))==k,k
        if ed.get_lod_material_slot(mesh,k,0)!=0:ed.set_lod_material_slot(mesh,0,k,0)
    assert ed.set_lod_screen_sizes(mesh,thresholds)
assert mesh.get_num_lods()==4
info=[data(mesh,i)for i in range(4)]
assert info[0]==before
sizes=list(ed.get_lod_screen_sizes(mesh))
assert all(abs(x-y)<.0001 for x,y in zip(sizes,thresholds)),sizes
assert mesh.get_material(0)==original.get_material(0)
result=dict(asset=mesh.get_path_name(),screen=sizes,mesh=info)
if mode!='verify':assert lib.save_loaded_asset(mesh,False)
(out/('link_'+mode+'.json')).write_text(json.dumps(result,indent=2))
__result__=json.dumps(result)
