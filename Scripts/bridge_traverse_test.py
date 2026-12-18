"""PIE input tests for sidestep buffering and supported low poses. From a stopped editor."""
from bridge_live import py,call,out,capture,press
from bridge_motion_test import scene,speed
from bridge_support_test import pose
from bridge_playtest import hold
from concurrent.futures import ThreadPoolExecutor
from time import sleep
import json,math,sys
def start():
    call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
    sleep(2)
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
def queued():
    for a,b,y,dx in [('D','D',70,0),('D','A',0,0),('A','SpaceBar',-35,145),('SpaceBar','D',35,145)]:
        press('Zero')
        sleep(.45)
        speed(.34)
        try:
            press(a,.07);press(b,.07)
        finally:speed(1.)
        sleep(.96)
        after=pose()['actor']
        print('queued',a,b,after,flush=True)
        assert abs(after[0]-264-dx)<.2 and abs(after[1]-y)<3.8
    press('Zero');press('S',1.25)
    sleep(.44)
    assert abs(pose()['actor'][0]-242)<.1
    capture('west_limit')
def held():
    if not pose()['visible']:press('V')
    states=[]
    for lane in (4,5):
        for odd in (False,True):
            press('Zero')
            if lane==5:press('D');sleep(.46)
            if odd:press('S',.4)
            sleep(.58)
            tag=f'{lane+1}_'+('back' if odd else 'start')
            before=pose()
            speed(.52)
            try:
                with ThreadPoolExecutor(1) as pool:
                    job=pool.submit(hold,'C',3.1)
                    sleep(1.2)
                    low=pose()
                    capture('hold_'+tag)
                    job.result()
            finally:speed(1)
            sleep(.75)
            up=pose()
            print('brace',tag,before['head'],low['head'],up['head'],flush=True)
            states.append(dict(tag=tag,before=before,low=low,up=up))
            (out/'brace.json').write_text(json.dumps(states,indent=2))
            assert not low['head']==before['head']
            assert abs(low['head'][1]-17.5)<6.,low['head']
            assert 15.<before['head'][2]-low['head'][2]<28.
            assert math.dist(before['head'],up['head'])<.35
            for hand,y in [('L',0.),('R',35.)]:
                assert abs(low[hand+'_Hand'][1]-y)<1.,low[hand+'_Hand']
    press('V');press('Zero')
if __name__=='__main__':
    if 'current' not in sys.argv:start()
    if 'brace' not in sys.argv:queued()
    if 'queue' not in sys.argv:held()
    print('换索及低伏复验结束')
