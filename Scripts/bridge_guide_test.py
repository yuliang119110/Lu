"""Traverse both edges, then pause on the deck and back up to test context-dependent help."""
import json,time
from bridge_live import press,capture,py,out
from bridge_motion_test import scene
from bridge_wrap_test import command
from bridge_rhythm_test import state

def check_guide(name):
    press('P')
    time.sleep(.21)
    a=state()
    try:
        assert a[2],a
        capture(name)
        time.sleep(.31)
        b=state()
        assert b==a,(a,b)
    finally:
        if state()[2]:press('P')
    time.sleep(.3)
    assert not state()[2]
    return a

if __name__=='__main__':
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    stages={}
    try:
        for tag,lane,key in [('left',3,'A'),('right',4,'D')]:
            command('TravelAt 6589 %d'%lane)
            time.sleep(.36)
            at=state()
            assert 6588.9<at[0]<6589.1,at
            capture('at_'+tag)
            press('W',.38)
            blocked=state()
            assert blocked[0]==at[0]
            capture('blocked_'+tag)
            press(key)
            time.sleep(.57)
            press('W',.45)
            passed=state()
            assert passed[0]>6610,passed
            stages[tag]=[at,blocked,passed]
        command('TravelAt 8530 4')
        time.sleep(.4)
        press('W',.87)
        time.sleep(.38)
        stages['board']=check_guide('guide_board')
        assert stages['board'][0]>8600
        press('S',1.05)
        time.sleep(.36)
        stages['back']=check_guide('guide_lip')
        assert abs(stages['back'][0]-8550)<.05,stages
        press('Zero')
        time.sleep(.46)
        stages['reset']=check_guide('guide_chain')
        assert abs(stages['reset'][0]-264)<.05
        print(stages)
        (out/'guide.json').write_text(json.dumps(stages,indent=2))
    finally:
        if state()[2]:press('P')
        py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(False)')
