"""Update only named scenery in the existing map, before PIE."""
import unreal as u,json,random,math
from pathlib import Path
assert not u.EditorLevelLibrary.get_pie_worlds(False)
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
qa=proj.parents[1]/'models/previews/finish14/gorge'
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=='L_LudingBridge1935'
a={o.get_actor_label():o for o in actors.get_all_level_actors()}
def asset(key):
    x=u.load_asset('/Game/Art/Gorge/'+key)
    assert x,key
    return x
log={}
for label,mesh,mat in [('DaduRiver_RapidsSurface','SM_Rapids','M_Spate'),('DaduRiver_BankTerraces','SM_RiverShelves','M_Shale'),('DaduRiver_Breakers','SM_GorgeTalus','M_Boulders'),('Bridge_RockFootings','SM_GorgeSpurs','M_Shale'),('Bridge_GatePiers','SM_GatePiers','M_Piers'),('Bridge_ScorchedEnds','SM_SmoulderingWood','M_Coals')]:
    actor=a.get(label)
    if not actor:
        actor=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector())
        actor.set_actor_label(label)
    c=actor.static_mesh_component
    actor.modify();c.modify()
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    actor.set_actor_transform(u.Transform(),False,True)
    c.set_static_mesh(asset(mesh));c.set_material(0,asset(mat))
    c.set_cast_shadow(mesh in ('SM_GatePiers','SM_SmoulderingWood'))
    pos,extent=actor.get_actor_bounds(False)
    log[label]=[[round(v.x,3),round(v.y,3),round(v.z,3)] for v in [pos,extent]]
    if mesh=='SM_Rapids':assert abs(pos.x-5080)<1 and abs(pos.z+3180)<3
for name,key in [('LudingBridge_13Chains_HISM','MI_ChainWet'),('LudingBridge_CharredPlanks_HISM','MI_BoardWet'),('Rain_SplitTimber','MI_BoardWet')]:
    c=a[name].get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
    c.modify();c.set_material(0,asset(key))
    log[name]=c.get_instance_count()
rng=random.Random(10160)
c=a['Rain_RiverMist'].get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
c.modify();c.clear_instances()
c.set_material(0,asset('M_Spindrift'))
assert c.get_static_mesh().get_name()=='Plane' if hasattr(c,'get_static_mesh') else c.static_mesh.get_name()=='Plane'
spray=[]
points=json.loads((qa/'banks.json').read_text())['splash']
rng.shuffle(points)
for i,(x,y,size) in enumerate(points[:62]):
    # Concentrate mist around projecting rocks. The central channel stays legible.
    w=rng.uniform(2.3,4.6)*size
    h=rng.uniform(1.52,2.72)*size
    spray.append(u.Transform(location=u.Vector(100*x,-100*y,-3145.+h*19),rotation=u.Rotator(pitch=rng.uniform(30,64),yaw=rng.uniform(-165,165)),scale=u.Vector(h,w,1)))
for i in range(14):
    spray.append(u.Transform(location=u.Vector(rng.uniform(580,9720),rng.uniform(-4600,4750),rng.uniform(-3110,-2920)),rotation=u.Rotator(pitch=rng.uniform(12,36),yaw=rng.uniform(-165,165)),scale=u.Vector(rng.uniform(7.2,13.4),rng.uniform(11.,18.),1)))
c.add_instances(spray,False,True)
log['spray']=c.get_instance_count()
for i,v in enumerate((12.,18.,22.),1):
    lamp=a[f'Light_EastBridgeFire_{i}'].light_component
    lamp.modify()
    lamp.set_intensity(v)
fog=a['Fog_ColdRainGorge'].component
fog.modify()
fog.set_fog_density(.023)
fog.set_fog_height_falloff(.071)
fog.set_fog_inscattering_color(u.LinearColor(.142,.201,.256,1))
fog.set_start_distance(720)
assert levels.save_current_level()
(qa/'level.json').write_text(json.dumps(log,indent=2))
__result__=json.dumps(log)
