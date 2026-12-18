"""Carry the walkable deck over the underside of the burnt edges, following the actual sag."""
import unreal as u, json, math
from pathlib import Path
assert not u.EditorLevelLibrary.get_pie_worlds(False)
assert not u.EditorLoadingAndSavingUtils.get_dirty_map_packages()
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=='L_LudingBridge1935'
actors={a.get_actor_label():a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()}
c=actors['LudingBridge_CharredPlanks_HISM'].get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
loc=[c.get_instance_transform(i,True) for i in range(c.get_instance_count())]
keep=[t for t in loc if t.translation.x<8399.9 or t.translation.x>10288.1]
assert len(loc)-len(keep) in (54,55,60),len(loc)-len(keep)
boards=[]
for i in range(60):
    x=8400.+32.*i
    dz=52680.*(math.cosh((min(x,10160.)-5080)/52680.)-math.cosh(5080/52680.))
    tilt=math.degrees(math.atan(math.sinh((x-5080.)/52680.)))
    if x>=10160.:tilt=0.
    yaw=90.+.42*math.sin(i*2.63)
    rot=u.MathLibrary.compose_rotators(u.Rotator(yaw=yaw),u.Rotator(pitch=tilt))
    # Give both feet a landing surface at the +/-138 cm lane clamps.
    # Leave the uneven timber ends and small joints visible outside the supports.
    y=3.55*math.cos(i*2.23)
    span=3.19+.16*(.5+.5*math.cos(i*3.32))+.02*abs(y)
    t=u.Transform(location=u.Vector(x,y,dz+4.5),rotation=rot,scale=u.Vector(span,1,1))
    normal=t.rotation.rotate_vector(u.Vector(0,0,1))
    assert abs(normal.x+math.sin(math.radians(tilt)))<.0001 and normal.z>.99
    boards.append(t)
def apply(v,rows):
    v.modify()
    v.clear_instances()
    v.add_instances(rows,False,True)
    assert v.get_instance_count()==len(rows)
apply(c,sorted(boards+keep,key=lambda t:t.translation.x))
# Shift loose shards off the load-bearing portion, retain their surface material.
s=actors['Rain_SplitTimber'].get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
bits=[s.get_instance_transform(i,True) for i in range(s.get_instance_count())]
for t in bits:
    p=t.translation
    if 8370<p.x<8725:
        t.translation=u.Vector(p.x+410.,p.y,p.z+52680.*(math.cosh((p.x+410.-5080.)/52680.)-math.cosh((p.x-5080.)/52680.)))
apply(s,bits)
assert u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
__result__=json.dumps(dict(board_count=c.get_instance_count(),east_deck=len(boards),decals=len(bits)))
