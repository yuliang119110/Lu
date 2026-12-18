"""A/B test a repeated key, alternating keys and the pause overlay in the actual local game."""
from bridge_live import press,capture,out,py
from bridge_motion_test import speed,scene
import time,json
def state():
    return json.loads(py(scene+"""
v=p.get_actor_location()
__result__=json.dumps([round(v.x,3),round(u.GameplayStatics.get_time_seconds(w),4),u.GameplayStatics.is_game_paused(w)])
"""))
def rhythm(name,keys):
    speed(1.)
    press('Zero');time.sleep(.55)
    speed(.42)
    before=state();pts=[]
    for i,k in enumerate(keys):
        while True:
            current=state()
            remaining=i*.386+before[1]-current[1]
            if remaining<.04: break
            time.sleep(max(0.,remaining/.42-.096))
        pts.append(current)
        press(k,.115)
    time.sleep(.62)
    capture(name)
    speed(1.)
    time.sleep(1.6)
    finish=state()
    intervals=[round(b[1]-a[1],3)for a,b in zip(pts,pts[1:])]
    print(name,intervals,finish[0]-before[0])
    assert all(.22<s<.62 for s in intervals)
    return dict(inputs=keys,samples=pts,advance_cm=round(finish[0]-before[0],2))
if __name__=='__main__':
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    press('Zero');time.sleep(.62)
    press('P');time.sleep(.15)
    a=state()
    try:
        assert a[2]
        capture('guide')
        time.sleep(.72)
        b=state()
        assert b==a,(a,b)
    finally:
        if state()[2]:press('P')
    time.sleep(.3)
    assert not state()[2]
    try:
        one=rhythm('same','Q'*8)
        two=rhythm('alternate','QE'*4)
        assert two['advance_cm']>one['advance_cm']*1.35>65
        (out/'rhythm.json').write_text(json.dumps(dict(pause=[a,b],single=one,alternating=two),indent=2))
    finally:
        speed(1.)
        press('Zero')
