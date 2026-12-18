"""Play from the current start via the gap, the supply pack and the gate.
Normal movement inputs and checkpoint retries only. No actor teleportation.
Pass 'gap' to take the centre lane to the edge first instead of going directly right.
"""
import sys,json,math,time
from bridge_live import press,py,capture,call,out
from bridge_traverse_test import start
from bridge_motion_test import scene
from bridge_wrap_test import report
def inspect():
    return json.loads(py(scene+"""
pos=p.get_actor_location()
eye=p.get_component_by_class(u.CameraComponent).get_world_location()
allies=[a for a in u.GameplayStatics.get_all_actors_of_class(w,u.Actor) if 'LudingComradeActor' in a.get_name()]
packs=[m for a in allies for m in a.get_components_by_class(u.StaticMeshComponent) if m.get_name()=='SupplyPackMesh']
flags=[a for a in u.GameplayStatics.get_all_actors_of_class(w,u.StaticMeshActor) if a.actor_has_tag('VictoryRedFlag')]
vanguard=[a.get_component_by_class(u.SkeletalMeshComponent) for a in allies if abs(a.get_actor_location().x-6500)<58]
arms=[round(meshes[side+'Grip'].get_world_location().y,2) for side in ('Left','Right')]
__result__=json.dumps(dict(x=round(pos.x,2),y=round(pos.y,2),hands=arms,won=any(not a.get_editor_property('hidden') for a in flags),satchel=any(m.is_visible() for m in packs),body=[[round(abs(m.get_world_location().y-eye.y),2),m.is_visible()] for m in vanguard],time=u.GameplayStatics.get_time_seconds(w)))
"""))
def log(label,shot=True):
    sample=inspect()
    sample['label']=label
    sample['bandages'],sample['hp'],_,_=report()
    print(label,sample,flush=True)
    track.append(sample)
    (out/'crossing.json').write_text(json.dumps(track,indent=2))
    if shot:capture(label)
    return sample
def run(gap):
    press('Zero')
    time.sleep(.46)
    if not gap:press('D');time.sleep(.47)
    approach=inspected=passed=False
    for i in range(52):
        v=log('part%02d'%i)
        if v['won']:
            assert v['x']>=10250 and abs(v['y'])<=138
            capture('victory')
            assert passed if gap else (inspected and approach)
            press('Enter')
            time.sleep(.65)
            reset=log('restart')
            assert abs(reset['x']-264)<1 and not reset['won'] and reset['hp']==100
            return
        if v['hp']<=0:
            press('Enter')
            time.sleep(.45)
            continue
        x=v['x']
        if gap and passed and 5950<=x<=6380 and abs(v['y'])<14:
            # On a retry after a successful edge check, change lanes early.
            press('D')
            time.sleep(.48)
        if gap and 6588<=x<6590 and abs(v['y'])<14:
            press('W',.47)
            now=log('edge')
            assert abs(now['x']-x)<.05
            if now['hp']<=0:continue
            press('D')
            time.sleep(.85)
            after=log('escape')
            if after['hp']<=0:continue
            # The swaying body moves up to 12.5 cm. The planted hands are
            # fixed to the sixth and seventh rails and are the real check.
            assert abs(after['y']-35)<12.6 and after['hands']==[35.,70.],after
            passed=True
        if not gap and not approach and 6160<x<6350 and 20<v['y']<50:
            approach=v['satchel']
            if approach:capture('supply_approach')
        if not gap and approach and not inspected and 6400<=x<=6525 and 20<v['y']<50:
            assert not v['satchel'],v
            assert v['body'] and all(gapY>49 or not shown for gapY,shown in v['body']),v
            inspected=True
            capture('after_supply')
        if x>8570 and abs(v['y'])>88:
            press('A' if v['y']>0 else 'D',.19)
        if x>=8600:
            duration=3.8
        elif not gap and not inspected and x<6400:
            goal=6260 if not approach else 6460
            if not approach and x>=6330:
                press('S',min(1.,(x-6260)/125.));continue
            duration=max(.12,min(6.2,(goal-x)/162.8))
        elif not gap and not inspected:
            press('S',min(1.6,max(.12,(x-6460)/125.)));continue
        else:duration=min(6.2,max(.65,(8700-x)/162.8))
        press('W',duration)
        time.sleep(.2)
    raise AssertionError('route did not finish')
if __name__=='__main__':
    track=[]
    if 'current' not in sys.argv:start()
    run('gap' in sys.argv)
