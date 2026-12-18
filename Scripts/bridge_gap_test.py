"""六号索 64.6 米相机穿入队友回归。使用真实输入，记录先锋与镜头横向间距。"""
from bridge_live import call,press,capture,py
from bridge_crossing import state
from time import sleep
call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
sleep(2)
py("import unreal as u;w=u.EditorLevelLibrary.get_pie_worlds(False)[0];u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)")
press("Zero")
satchel=False
def pack_visible():
    return py("""import unreal as u
w=u.EditorLevelLibrary.get_pie_worlds(False)[0]
packs=[m for a in u.GameplayStatics.get_all_actors_of_class(w,u.Actor) if 'LudingComradeActor' in a.get_name() for m in a.get_components_by_class(u.StaticMeshComponent) if m.get_name()=='SupplyPackMesh']
__result__=str(sum(m.is_visible() and m.static_mesh.get_name()=='SM_BridgeSupplies' for m in packs))""")=="1"
press('D')
sleep(.4)
inspected=False
for i in range(32):
    x,y,won=state()
    print(i,x,y,won,flush=True)
    if won:
        capture('last_victory')
        break
    if not satchel and 6180<=x<6350 and 15<y<55:
        satchel=pack_visible()
        print('补给可见',satchel,flush=True)
        capture('supply_approach')
    if not inspected and 6390<=x<=6540 and 15<y<55:
        separation=py("""import unreal as u,json
w=u.EditorLevelLibrary.get_pie_worlds(False)[0]
p=u.GameplayStatics.get_player_pawn(w,0)
eye=p.get_component_by_class(u.CameraComponent).get_world_location()
a=next(a for a in u.GameplayStatics.get_all_actors_of_class(w,u.Actor) if 'LudingComradeActor' in a.get_name() and abs(a.get_actor_location().x-6500)<55)
m=a.get_component_by_class(u.SkeletalMeshComponent)
__result__=json.dumps([eye.y,m.get_world_location().y,abs(m.get_world_location().y-eye.y),m.is_visible()])""")
        print("镜头、先锋横坐标与间距（厘米）、可见性",separation,flush=True)
        capture('gap_after')
        import json
        assert json.loads(separation)[2]>49
        assert not pack_visible()
        inspected=True
    press('Enter')
    x,y,won=state()
    if i%2==0:press('T')
    if i%3==2:press('H')
    if x<6390 and not inspected:
        target=6280 if not satchel and x<6180 else 6460
        seconds=max(.16,min(7.,(target-x)/162.8))
    elif x>6540 and not inspected:
        press('S',min(1.5,max(.1,(x-6460)/125.)))
        continue
    else:
        seconds=4 if x>=8600 else 6
    press('W',seconds)
    sleep(.16)
assert inspected and state()[2]
