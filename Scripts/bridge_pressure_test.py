"""慢放并从游戏组件读取抓点、松指、屈肘、纱布、镜头。会重开关卡。"""
from bridge_live import call,py,press,capture,out
from bridge_motion_test import scene,speed
from bridge_playtest import hold
from concurrent.futures import ThreadPoolExecutor
import time,json,sys

def read():
    record=json.loads(py(scene+"""
def hand(m):
    assert m.is_visible(),m.get_name()
    v=m.get_world_location()
    def f(k):return m.get_morph_target(k)
    return dict(pos=[round(z,3) for z in (v.x,v.y,v.z)],open=f('Reach'),turn=f('ForwardReach'),
        curl=[f('Curl%02d'%i) for i in range(1,8)],lift=f('LiftElbow'),brace=f('BraceSleeve'),cloth=f('BraceDressing'),drop=f('DropSleeve'))
cam=p.get_component_by_class(u.CameraComponent)
__result__=json.dumps(dict(x=p.get_actor_location().x,roll=cam.get_editor_property('relative_rotation').roll,
    hands=[hand(meshes[k]) for k in ('LeftGrip','RightGrip')]))
"""))
    print(json.dumps(record),flush=True)
    return record

def smooth(t):
    t=min(max(0,t),1)
    return t*t*(3-2*t)
def check(r):
    left,right=r['hands']
    assert not min(left['open'],right['open'])
    assert abs(left['cloth']-left['brace'])<.001
    assert abs(r['roll'])<.23
    for m in [left,right]:
        assert abs(m['turn']-.4*m['open'])<.001
        for i,c in enumerate(m['curl'],1):assert abs(c-max(0,1-abs(m['open']*8/.65-i)))<.001,(m,i,c)
        expected=smooth((94-m['pos'][0]+r['x'])/48)*(1-.55*smooth(m['lift']/.8))
        assert abs(expected-m['brace'])<.002,(expected,m['brace'])

def main():
    if 'current' not in sys.argv:
        call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
        time.sleep(2)
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    press('Zero')
    time.sleep(.7)
    visible=scene+"__result__=json.dumps([meshes[k].is_visible() for k in ['LeftGrip','RightGrip','TPBodyMesh']])"
    if json.loads(py(visible))==[False,False,True]:
        press('V')
        time.sleep(.55)
    assert json.loads(py(visible))[:2]==[True,True]
    start=read()
    check(start)
    capture('pressure_start')
    speed(.043)
    samples=[]
    try:
        with ThreadPoolExecutor(1) as pool:
            job=pool.submit(hold,'W',18.)
            for i in range(20):
                r=read()
                samples.append(r)
                if job.done():break
                capture('pressure_%02d'%i)
                if r['x']-start['x']>=73:break
                time.sleep(.14)
            job.result()
    finally:
        speed(1.)
    time.sleep(.65)
    stop=read()
    capture('pressure_stop')
    for r in samples+[stop]:check(r)
    assert all(m['open']==0 for m in stop['hands'])
    assert max(r['roll'] for r in samples)>.1 and min(r['roll'] for r in samples)<-.1
    for side in (0,1):
        spans={}
        for r in samples:
            a,b=r['hands'][side],r['hands'][1-side]
            if not a['open'] and b['open']>.1:spans.setdefault(tuple(a['pos']),[]).append(a['brace'])
        diff=max(max(v)-min(v) for v in spans.values())
        print('锁定支撑点时屈肘权重变化',side,diff,flush=True)
        assert diff>.16
    press('D')
    time.sleep(.7)
    side=read()
    check(side)
    assert [m['pos'][1] for m in side['hands']]==[0,70]
    capture('pressure_side')
    press('A')
    time.sleep(.7)
    with ThreadPoolExecutor(1) as pool:
        job=pool.submit(hold,'C',5.)
        time.sleep(1.3)
        hang=read()
        capture('pressure_hang')
        job.result()
    assert all(m['drop']>.99 and not m['brace'] for m in hang['hands'])
    time.sleep(.85)
    check(read())
    capture('pressure_back')
    print('前探支撑、停止、换索和悬垂通过')
if __name__=='__main__':main()
