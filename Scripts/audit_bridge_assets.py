"""在编辑器模式只读复核保存的关卡及近景资源，配合 bridge_live.py 运行。"""
import json, math, unreal as u
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).parents[1]
layout=json.loads((root/'webxr_preview/assets/scene/chain_layout.json').read_text())
actors={a.get_actor_label():a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()}
assert not u.EditorLevelLibrary.get_pie_worlds(False)
c=actors['LudingBridge_13Chains_HISM'].get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
assert c.get_instance_count()==len(layout['links'])==12236
stats={'links':c.get_instance_count(),'lanes':len(layout['chains']),'max_position_error_cm':0.,'min_axis_dot':1.,'mesh_slots':{}}
for idx,(lane,x,z,slope,flat,_) in enumerate(layout['links']):
    t=c.get_instance_transform(idx,True)
    origin=u.Vector(x*100,layout['chains'][lane]['x']*100,z*100)
    dist=(t.translation-origin).length()
    stats['max_position_error_cm']=max(stats['max_position_error_cm'],dist)
    v=t.rotation.rotate_vector(u.Vector(0,0,1))
    dot=v.x*math.cos(slope)-v.z*math.sin(slope)
    stats['min_axis_dot']=min(stats['min_axis_dot'],dot)
    assert dist<.05 and dot>.9999,idx
    assert (abs(t.rotation.rotate_vector(u.Vector(0,1,0)).z)<.1)==bool(flat)
for key,dressing in [('SK_ClaspL','M_DressingDone'),('SK_ClaspR',None),('SK_BridgeHeld',None),
        ('SK_BridgePlantL','M_DressingDone'),('SK_BridgePlantR',None),('SK_BandageL','M_Dressing'),('SK_BandageR','M_GauzeRoll')]:
    asset=u.load_asset('/Game/Art/BridgeHands/'+key)
    assert asset and asset.skeleton,key
    mats={str(s.material_slot_name):s.material_interface.get_name() for s in asset.materials}
    assert mats['Skin']=='M_GripSkin' and mats['Cloth']=='M_GripTwill' and mats['Seam']=='M_GripCuff',(key,mats)
    if dressing:assert mats['Gauze']==dressing
    if key!='SK_BridgeHeld':assert mats['Iron']=='MI_CuffButton'
    stats['mesh_slots'][key]=mats
gauze=u.load_asset('/Game/Art/BridgeHands/SK_BridgeGauze')
assert gauze and gauze.skeleton
slots={str(s.material_slot_name):s.material_interface.get_name() for s in gauze.materials}
assert slots=={'Gauze':'M_Dressing','Coil':'M_GauzeRoll'},slots
stats['mesh_slots']['SK_BridgeGauze']=slots
body=u.load_asset('/Game/Art/Characters/SK_RedArmySoldier')
uniform={str(s.material_slot_name):s.material_interface.get_name() for s in body.materials}
for slot,part in [('Human_body','Face'),('Human_low-poly','Eye'),('Human_short02','Hair'),('straw','Braid'),
                  ('cap_cloth','Cap'),('Human_male_casualsuit05','Coat')]:
    assert uniform[slot]=='M_March'+part,(slot,uniform)
    mat=u.load_asset('/Game/Art/Uniform/M_March'+part)
    assert mat and mat.get_editor_property('used_with_skeletal_mesh')
stats['mesh_slots']['SK_RedArmySoldier']=uniform
stats['vertices_per_lod']={}
ed=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
for key in stats['mesh_slots']:
    asset=body if key==body.get_name() else u.load_asset('/Game/Art/BridgeHands/'+key)
    verts=[ed.get_num_verts(asset,i) for i in range(u.SkeletalMeshEditorSubsystem.get_lod_count(asset))]
    assert verts and min(verts)>0,(key,verts)
    stats['vertices_per_lod'][key]=verts
stats['link_triangles_lod0']=c.static_mesh.get_num_triangles(0)
assert c.static_mesh==u.load_asset('/Game/Art/Chains/SM_ChainLink')
stats['link_material']=c.get_material(0).get_name()
stats['link_triangles']=[c.static_mesh.get_num_triangles(i) for i in range(c.static_mesh.get_num_lods())]
assert stats['link_material']=='MI_ChainWet' and stats['link_triangles']==[768,224,80,48]
for name in ['Coat','Normal','Eye','Hair','Face','Braid']:
    tex=u.load_asset('/Game/Art/Uniform/T_March'+name)
    assert tex and tex.get_editor_property('srgb')==(name!='Normal')
    assert tex.get_editor_property('max_texture_size')==(512 if name in ('Hair','Eye','Braid') else 2048)
stats['scenery']={}
for name,mesh,material,count in [
        ('Rain_RiverMist','Plane','M_Spindrift',76),('Rain_SplitTimber',None,'MI_BoardWet',165),
        ('LudingBridge_13Chains_HISM',None,'MI_ChainWet',12236),
        ('LudingBridge_CharredPlanks_HISM','SM_CharredPlank','MI_BoardWet',77),
        ('DaduRiver_RapidsSurface','SM_Rapids','M_Spate',1),
        ('DaduRiver_BankTerraces','SM_RiverShelves','M_Shale',1),
        ('DaduRiver_Breakers','SM_GorgeTalus','M_Boulders',1),
        ('Bridge_RockFootings','SM_GorgeSpurs','M_Shale',1),
        ('Bridge_GatePiers','SM_GatePiers','M_Piers',1),
        ('Bridge_ScorchedEnds','SM_SmoulderingWood','M_Coals',1)]:
    sc=actors[name].get_component_by_class(u.StaticMeshComponent)
    v,mat=sc.static_mesh.get_name(),sc.get_material(0).get_name()
    num=sc.get_instance_count() if isinstance(sc,u.InstancedStaticMeshComponent) else 1
    assert (not mesh or mesh==v) and mat==material and count==num,(name,v,mat,num)
    stats['scenery'][name]=[v,mat,num]
    if mesh=='SM_CharredPlank':
        t=[sc.get_instance_transform(k,True) for k in range(num)]
        rows=[b for b in t if 8399.<b.translation.x<10289.]
        assert len(rows)==60
        for k,b in enumerate(rows):
            x=8400.+32*k
            dz=52680.*(math.cosh((min(x,10160.)-5080)/52680.)-math.cosh(5080/52680.))
            assert abs(b.translation.x-x)<.01 and abs(b.translation.z-dz-4.5)<.01
            n=b.rotation.rotate_vector(u.Vector(0,0,1))
            assert abs(n.x+n.z*(math.sinh((x-5080)/52680.) if x<10160. else 0.))<.0005
            assert .5*b.scale3d.x*100-abs(b.translation.y)>159
for name in ['T_Blaze','T_Vapour']:
    img=u.load_asset('/Game/Art/Gorge/'+name)
    stats[name]=[img.blueprint_get_size_x(),img.blueprint_get_size_y()]
    assert stats[name]==[2048,1024]
for name in ['M_Blaze','M_Plume','M_Sparks','M_Drops']:
    assert u.load_asset('/Game/Art/Gorge/'+name),name
for name,expected in [('M_InsideElbow',True),('M_GripTwill',False)]:
    mat=u.load_asset('/Game/Art/BridgeHands/'+name)
    assert bool(u.MaterialEditingLibrary.get_material_property_input_node(mat,u.MaterialProperty.MP_WORLD_POSITION_OFFSET))==expected
cuff=u.load_asset('/Game/Art/BridgeHands/M_GripCuff')
stats['cuff']=cuff.get_name()
sun=actors['Light_StormOvercastSun'].light_component
bounce=actors['Light_StormAmbientBounce'].light_component
assert sun.get_editor_property('forward_shading_priority')>bounce.get_editor_property('forward_shading_priority')
assert actors['Bridge_Gate_EaveBounce'].light_component.get_editor_property('intensity')==480.
assert cuff.get_editor_property('used_with_morph_targets') and cuff.get_editor_property('used_with_skeletal_mesh')
stats['animations']={}
for name,frames in [('Anim_BridgeCrawl',60),('Anim_BridgeBrace',60),('Anim_BridgePlant',2),('Anim_BridgeDress',121),('Anim_BridgeDeck',182)]:
    clip=u.load_asset('/Game/Art/Characters/'+name)
    assert clip.get_editor_property('skeleton')==u.load_asset('/Game/Art/Characters/SK_RedArmySoldier').skeleton
    stats['animations'][name]=clip.get_play_length()
    assert abs(clip.get_play_length()-frames/30.)<.01
xr=u.load_asset('/Game/Input/Bridge/IMC_Bridge')
stats['xr']={m.action.get_name():str(m.key.get_editor_property('key_name')) for m in xr.get_editor_property('default_key_mappings').get_editor_property('mappings')}
assert len(set(stats['xr'].values()))==11
(root/'models/previews/finish14/audit.json').write_text(json.dumps(stats,indent=2))
__result__=json.dumps(stats)
