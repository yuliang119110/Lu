"""Observe the player's deck jump relative to the actor and the local incline in PIE."""
import json
import math
import sys
import time
from concurrent.futures import ThreadPoolExecutor

from bridge_deck_controls_test import on_deck, sample
from bridge_live import capture, out, press, py
from bridge_motion_test import scene, speed
from bridge_playtest import hold


def pose():
    return json.loads(py(scene+"""
m=meshes['TPBodyMesh']
def xyz(v):return [round(q,5) for q in (v.x,v.y,v.z)]
names=['pelvis','head','thigh_l','calf_l','foot_l','ball_l','thigh_r','calf_r','foot_r','ball_r','L_Hand','R_Hand']
__result__=json.dumps(dict(t=u.GameplayStatics.get_time_seconds(w),
    actor=xyz(p.get_actor_location()),third=m.is_visible(),
    bones={n:xyz(m.get_socket_transform(n,u.RelativeTransformSpace.RTS_COMPONENT).translation) for n in names}))
"""))


def sample_jump(running):
    on_deck()
    speed(.16)
    name='run' if running else 'stand'
    with ThreadPoolExecutor(1) as pool:
        moving=None
        if running:
            moving=pool.submit(hold,'W',10.)
            time.sleep(1.22)
        before=pose()
        press('SpaceBar',.08)
        frames=[before]
        shots=iter([(.08,'launch'),(.39,'apex'),(.72,'descent'),(.91,'land'),(1.16,'end')])
        at,label=next(shots)
        for _ in range(110):
            frame=pose()
            frames.append(frame)
            dt=frame['t']-before['t']
            if dt>=at:
                capture(name+'_'+label)
                frame['shot']=label
                if label=='end':break
                at,label=next(shots)
            time.sleep(.04)
        else:
            raise AssertionError('Jump did not finish')
        if moving:moving.result()
    speed(1.)
    (out/('jump_'+name+'.json')).write_text(json.dumps(frames,indent=1))
    return frames


def stats(frames):
    def support(x):
        return 52680.*(math.cosh((x-5080.)/52680.)-math.cosh(5080./52680.))+6.
    def height(r):
        return r['actor'][2]-support(r['actor'][0])
    assert all(row['third'] for row in frames)
    peak=max(frames,key=height)
    b=frames[0]['bones']
    def extent(n):
        return max(math.dist(r['bones'][n],b[n]) for r in frames)
    return dict(count=len(frames),travel=round(frames[-1]['actor'][0]-frames[0]['actor'][0],2),
                peak=round(height(peak),3),ended=round(height(frames[-1]),3),
                knee_cm=[round(extent('calf_'+s),3) for s in 'lr'],
                ankle_cm=[round(extent('foot_'+s),3) for s in 'lr'],
                pelvis_drop_cm=round(b['pelvis'][2]-min(r['bones']['pelvis'][2] for r in frames if r['t']-frames[0]['t']>.86),3))


if __name__=='__main__':
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    try:
        result={}
        for name in ['stand','run']:
            data=stats(sample_jump(name=='run'))
            result[name]=data
            print(name,data,flush=True)
            (out/'jump_summary.json').write_text(json.dumps(result,indent=2))
            assert 86<data['peak']<98 and abs(data['ended'])<.03
            if name=='run':
                assert data['travel']>320
            else:
                assert abs(data['travel'])<.03
                if '--baseline' not in sys.argv:
                    assert min(data['knee_cm'])>4 and min(data['ankle_cm'])>7
                    assert data['pelvis_drop_cm']>3
    finally:
        speed(1.)
        press('Zero')
        if sample()['third']:press('V')
        py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(False)')
