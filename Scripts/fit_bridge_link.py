"""Apply a measured, sub-millimetre relief to LOD0 without changing grips or layout.

Run through bridge_live.py with no PIE session. Default is verify. 'trial' builds
only the developer comparison. 'install' copies the checked result to the level
asset. The keyed vertex set refers to this precise original FBX vertex order.
"""
import hashlib, json, math
from pathlib import Path
import unreal as u

mode=globals().get('contact_mode','verify')
assert mode in ('trial','install','verify')
assert not u.EditorLevelLibrary.get_pie_worlds(False)
assert not u.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not u.EditorLoadingAndSavingUtils.get_dirty_content_packages()
out=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).parents[1]/'models/previews/finish14'
lib=u.EditorAssetLibrary
ed=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
src='/Game/Art/Chains/SM_ChainLink'
control='/Game/Developers/BridgeReview/SM_LinkTrial'
test='/Game/Developers/BridgeReview/SM_LinkContact'
original='321dc297bf013ab7f3a45f3512be70edf7814604aa4488fcbd4157f1f94c800a'
adjusted='1b74bd0637687e2747374166dddf8026d446fdcbee23ad5c819b577d5f44924c'
# Triangle corners identified by the original contact audit. Use distance to
# the patch in local space so that UV splits and each side get the same offset.
patch=(122,123,135,136,137,148,149,150,161,162,163,175,176,202,203,206,
       207,208,216,217,220,229,230,231,232,241,242,243,244,245,246,247,
       254,255,256,257,258,259,260,268,269,270,271,272,300,301,304,305,314,315,318,319)
def xyz(p):return p.x,p.y,p.z
def points(desc):
    return [xyz(desc.get_vertex_position(u.VertexID(i))) for i in range(desc.get_vertex_count())]
def digest(verts):
    return hashlib.sha256(repr([tuple(round(x,5) for x in v)for v in verts]).encode()).hexdigest()
def check(mesh):
    assert mesh.get_num_lods()==4 and [mesh.get_num_triangles(i)for i in range(4)]==[768,224,80,48]
    assert len(mesh.get_editor_property('static_materials'))==1
    assert all(mesh.get_num_sections(i)==1 and ed.get_lod_material_slot(mesh,i,0)==0 for i in range(4))
    meshes=[mesh.get_static_mesh_description(i) for i in range(4)]
    return dict(keys=[digest(points(m)) for m in meshes],screen=list(ed.get_lod_screen_sizes(mesh)),
                material=mesh.get_material(0).get_path_name(),collisions=ed.get_simple_collision_count(mesh))
def relieve(vertices):
    mm=[tuple(x*10. for x in p)for p in vertices]
    result=[]
    for x,y,z in mm:
        distance=min(math.dist((abs(x),y,abs(z)),(abs(mm[k][0]),mm[k][1],abs(mm[k][2]))) for k in patch)
        t=max(0.,1.-distance/9.)
        amount=.098*t*t*(3.-2.*t) if abs(y)<=44.98 and abs(z)<=80.99 else 0.
        # Normal from the nearest point on the centreline of the forged oval.
        h=z-max(-36.,min(36.,z))
        a=1.-32.5/math.hypot(y,h)
        normal=(x,y*a,h*a)
        r=math.hypot(*normal)
        assert abs(r-12.5)<.012
        result.append(tuple((c-amount*n/r)*.1 for c,n in zip((x,y,z),normal)))
    return result
def set_points(desc,vals):
    for i,v in enumerate(vals):desc.set_vertex_position(u.VertexID(i),u.Vector(*v))
def copy_near(dst,source):
    assert dst!=source
    assert ed.set_lod_from_static_mesh(dst,0,source,0,True)==0
    assert digest(points(dst.get_static_mesh_description(0)))==adjusted
live=lib.load_asset(src)
expected=check(live)
assert expected['keys'][0] in (original,adjusted)
expected['keys'][0]=adjusted
if mode=='trial':
    # This is a separate, inactive source asset. Restore its in-memory copy
    # before saving the trial, including when the editor rejects a copy.
    base=lib.load_asset(control) if lib.does_asset_exist(control) else lib.duplicate_asset(src,control)
    assert check(base)['keys'][0]==original
    target=lib.load_asset(test) if lib.does_asset_exist(test) else lib.duplicate_asset(control,test)
    desc=base.get_static_mesh_description(0)
    before=points(desc)
    try:
        set_points(desc,relieve(before))
        assert digest(points(desc))==adjusted
        copy_near(target,base)
    finally:
        set_points(desc,before)
        assert check(base)['keys'][0]==original
else:
    target=live
    if mode=='install' and check(live)['keys'][0]==original:
        checked=lib.load_asset(test)
        assert check(checked)==expected
        copy_near(target,checked)
result=check(target)
assert result==expected,(result,expected)
if mode!='verify':assert lib.save_loaded_asset(target,False)
(out/('relief_'+mode+'.json')).write_text(json.dumps(result,indent=2))
__result__=json.dumps(result)
