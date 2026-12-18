"""PIE renderer and component checks. The optional panel preview does not emulate tracking."""
import time, json, sys, subprocess
from PIL import Image
from pathlib import Path
from bridge_live import call,py,out,press,capture
from bridge_motion_test import scene
from bridge_wrap_test import command
base=scene+"""
h=u.GameplayStatics.get_player_controller(w,0).get_hud()
def xyz(v):return [round(q,3) for q in (v.x,v.y,v.z)]
def describe(m):
    return [m.get_editor_property('skeletal_mesh_asset').get_name(),m.is_visible(),m.get_material(m.get_material_index('Cloth')).get_name(),xyz(m.get_world_location()),round(m.get_morph_target('Plant'),4)]
"""
def installed():
    """Read the real PIE components after a fresh editor start, without applying any overrides."""
    data=json.loads(py(base+"""
links=[v for a in u.GameplayStatics.get_all_actors_of_class(w,u.Actor)
       for v in a.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent) if v.get_instance_count()==12236]
assert len(links)==1
c=links[0]
def role(m):
    return m.get_editor_property('skeletal_mesh_asset').get_path_name()
def actor(m):
    keys=['cap_cloth','Human_male_casualsuit05','Human_low-poly','Human_short02','Human_body','straw']
    return dict(asset=role(m),uniform=[m.get_material(m.get_material_index(k)).get_name() for k in keys])
players=[meshes['TPBodyMesh']]+[a.get_component_by_class(u.SkeletalMeshComponent)
    for a in u.GameplayStatics.get_all_actors_of_class(w,u.Actor) if 'LudingComradeActor' in a.get_name()]
__result__=json.dumps(dict(stage=w.get_name(),hands=[role(meshes[k+'Grip']) for k in ('Left','Right')],
    bodies=[actor(m) for m in players],links=c.get_instance_count(),source=c.static_mesh.get_path_name(),
    material=c.get_material(0).get_name(),lods=[c.static_mesh.get_num_triangles(i) for i in range(c.static_mesh.get_num_lods())]))
"""))
    (out/'installed.json').write_text(json.dumps(data,indent=2))
    assert data['hands']==[f'/Game/Art/BridgeHands/SK_Clasp{key}.SK_Clasp{key}' for key in 'LR']
    assert data['source']=='/Game/Art/Chains/SM_ChainLink.SM_ChainLink'
    assert data['material']=='MI_ChainWet' and data['lods']==[768,224,80,48]
    assert len(data['bodies'])>=5
    for body in data['bodies']:
        assert body['asset']=='/Game/Art/Characters/SK_RedArmySoldier.SK_RedArmySoldier',body
        assert body['uniform']==['M_March'+a for a in ('Cap','Coat','Eye','Hair','Face','Braid')],body
    print('PIE startup components checked',len(data['bodies']),data['stage'])
def inspect():
    return json.loads(py(base+"""
rain={m.get_name():[m.static_mesh.get_name(),m.get_material(0).get_name(),m.get_instance_count(),
     xyz(m.get_instance_transform(0,True).translation),xyz(m.get_instance_transform(0,True).scale3d)]
     for m in p.get_components_by_class(u.InstancedStaticMeshComponent) if m.get_instance_count()}
arms={m:describe(meshes[m]) for m in ['LeftGrip','RightGrip']}
__result__=json.dumps(dict(rain=rain,arms=arms,pos=xyz(p.get_actor_location()),eye=xyz(p.get_component_by_class(u.CameraComponent).get_world_location())))
"""))
def panel(tag):
    return json.loads(py(base+f"""
tex=h.get_editor_property('readout')
layers=h.get_components_by_class(u.StereoLayerComponent)
r=dict(active=tex is not None,count=len(layers))
if tex:
    r.update(size=[tex.get_editor_property('size_x'),tex.get_editor_property('size_y')],shared=layers[0].get_texture()==tex,
        centre=xyz(layers[0].get_editor_property('relative_location')))
    u.RenderingLibrary.export_render_target(h,tex,{str(out)!r},{tag+'.exr'!r})
__result__=json.dumps(r)
"""))
def display():
    resets=[]
    for i,tag in enumerate(['controls','plant']):
        if i: command('TravelAt 8359 5')
        try:
            command('Readout 1')
            time.sleep(.78)
            config=panel('readout_'+tag)
            print(tag,config,flush=True)
            assert config['active'] and config['count']==1 and config['size']==[1536,864] and config['shared']
            raw=out/('readout_'+tag+'.exr')
            png=raw.with_suffix('.png')
            if raw.read_bytes()[:4]==bytes.fromhex('89504e47'):
                raw.replace(png)
            else:
                subprocess.run(['ffmpeg','-threads','2','-loglevel','error','-y','-i',str(raw),'-pix_fmt','rgba',str(png)],check=True)
            im=Image.open(png).convert('RGBA')
            assert im.size==(1536,864)
            mask=im.getchannel('A')
            assert mask.getextrema()==(0,255) and mask.getpixel((768,432))==0
            resets.append(config)
        finally:
            command('Readout 0')
            time.sleep(.38)
        assert panel('off')=={'active':False,'count':0}
    (out/'panel.json').write_text(json.dumps(resets,indent=2))
def verify():
    press('Zero')
    time.sleep(.63)
    a=inspect()
    print('initial',a,flush=True)
    expected={'RainStreaks':['SM_Raindrop','M_Drops',215],'Smoke':['Plane','M_Plume',50],
            'BurningTimber':['SM_FlameRibbon','M_Blaze',68],'Sparks':['SM_Spark','M_Sparks',72]}
    assert {k:v[:3] for k,v in a['rain'].items()}==expected
    time.sleep(.29)
    now=inspect()
    assert all(now['rain'][k][3:]!=a['rain'][k][3:] for k in expected)
    probes={}
    for name,x,lane in [('normal',264,4),('outer',3500,0),('left',6461,2),('right',6461,5),('edge',6589,4),('before',8288,4),('transition',8316,4),('plank',8359,5),('deck',8529,4),('return',3000,4)]:
        command(f'TravelAt {x} {lane}')
        time.sleep(.63)
        sample=inspect()
        print(name,sample['arms'],sample['eye'],flush=True)
        probes[name]=sample
        assert abs(sample['pos'][0]-x)<.1
        for side,arm in zip('LR',['LeftGrip','RightGrip']):
            mesh,seen,mat,pos,plant=sample['arms'][arm]
            timber=pos[0]>=8380
            assert seen and mesh==('SK_BridgePlant' if timber else 'SK_Clasp')+side
            if timber:
                assert plant>.99 and abs((pos[0]-8400)/32.-round((pos[0]-8400)/32.))<.01
            assert mat==('M_InsideElbow' if name in ['outer','left','right'] else 'M_GripTwill')
        if name in ('outer','left','right'):
            y=[v[3][1] for v in sample['arms'].values()]
            assert abs(sum(y)/2.-sample['eye'][1])<1.6,(name,y,sample['eye'])
        if name!='return':capture('at_'+name)
    (out/'runtime.json').write_text(json.dumps(probes,indent=2))
    press('Zero')
    print('live mesh assignments, sleeve, deck, weather, normal restoration passed',flush=True)
if __name__=='__main__':
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    if 'installed' in sys.argv:installed()
    if 'panel' in sys.argv:display()
    if 'runtime' in sys.argv:verify()
