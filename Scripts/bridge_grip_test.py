"""PIE 内慢放检查松指、前探、重新落索和收手，无需绑定外设。"""
from bridge_motion_test import scene, speed
from bridge_playtest import hold
from bridge_live import press,py,call,capture
from concurrent.futures import ThreadPoolExecutor
from time import sleep
from pathlib import Path
import json
def measure():
    data=json.loads(py(scene+"""
def hand(k):
    m=meshes[k]
    q=m.get_world_location()
    return [m.get_editor_property("skeletal_mesh_asset").get_name(),round(q.x,2),round(q.y,2),round(q.z,2),round(m.get_morph_target('Reach'),3),round(m.get_morph_target('ForwardReach'),3)]
__result__=json.dumps([round(p.get_actor_location().x,2),hand("LeftGrip"),hand("RightGrip")])
"""))
    print(data,flush=True)
    return data
if __name__=='__main__':
    call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
    sleep(2)
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    press('Zero')
    sleep(.6)
    capture('clasp_start')
    start=measure()
    assert start[1][0]=='SK_ClaspL' and start[2][0]=='SK_ClaspR'
    speed(.047)
    with ThreadPoolExecutor(1) as pool:
        task=pool.submit(hold,'W',11.)
        try:
            for i in range(12):
                sleep(.25)
                pose=measure()
                capture('clasp_%02d'%i)
                if task.done():break
        finally:
            speed(1.)
            task.result()
    sleep(.8)
    end=measure()
    assert end[1][-2:]==[0,0] and end[2][-2:]==[0,0]
    capture('clasp_stop')
    press('V')
    sleep(.5)
    print(py(Path('bridge_pose_audit.py').read_text()),flush=True)
    capture('clasp_tp')
    press('V')
    sleep(.4)
    capture('clasp_back')
