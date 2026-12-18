"""第一人称慢放检查。开始前停止 PIE，完成后保持播放供其他测试使用。"""
from bridge_live import call,press,capture,py
from bridge_motion_test import scene,speed
from bridge_playtest import during
from time import sleep
import json,sys

def sample():
    a=json.loads(py(scene+"""
def pose(m):
    q=m.get_world_location()
    return [round(v,3) for v in [q.x,q.y,q.z]+[m.get_morph_target(k) for k in ['Reach','ForwardReach','LiftElbow','DropSleeve','CrossSleeve','CrossDressing']]]
__result__=json.dumps([pose(meshes[k]) for k in ['LeftGrip','RightGrip']])
"""))
    print(a,flush=True)
    assert not (a[0][3] and a[1][3]),a
    return a

if 'current' not in sys.argv:call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
sleep(2)
py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
press('Zero')
sleep(.7)
a=sample()
capture('side_00')
speed(.026)
try:
    press('D')
    poses=[]
    for i in range(1,22):
        b=sample()
        poses.append(b)
        assert abs(b[0][7]-b[0][8])<.002
        assert all(abs(hand[5]-hand[7])<.002 for hand in b)
        if b[1][3]:assert b[0][:3]==a[0][:3]
        capture('side_%02d'%i)
        if abs(b[0][1])<.01 and not b[0][3]:break
        sleep(.19)
finally:speed(1.)
sleep(.45)
end=sample()
print('换索完成',end,flush=True)
assert end[0][1]==0 and end[1][1]==70
assert max(h[1][5] for h in poses)>.4 and max(h[0][5] for h in poses)>.4
press('A')
sleep(.6)
capture('side_back')
during('C',3,'hang')
sleep(.6)
sample()
press('W',1.1)
press('S',.3)
sleep(.65)
assert not any(v[3] for v in sample())
capture('reversal')
