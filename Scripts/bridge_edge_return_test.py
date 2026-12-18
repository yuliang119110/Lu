"""At either end of the gap, test a short retreat and returning to the lip. No lane switch until the return."""
import json,sys,time
from bridge_motion_test import scene,speed
from bridge_live import press,capture,py,out
from bridge_wrap_test import command
from bridge_rhythm_test import state

def sample(name,lane,lip,toward,away):
    def mark():
        time.sleep(.14)
        return state()[0]
    speed(1.)
    command('TravelAt %d %d'%(lip,lane))
    time.sleep(.49)
    speed(.64)
    init=mark()
    assert abs(init-lip)<.01
    press(toward,.32)
    blocked=mark()
    press(away,.22)
    retreat=mark()
    press(toward,.58)
    back=mark()
    capture(name+'_return')
    key='D' if lane==4 else 'A'
    press(key)
    time.sleep(.82)
    press(toward,.49)
    after=mark()
    capture(name+'_passed')
    direction=1 if toward=='W' else -1
    rec=dict(initial=init,blocked=blocked,retreat=retreat,returned=back,passed=after)
    print(name,rec,flush=True)
    assert abs(blocked-lip)<.03 and 4<(lip-retreat)*direction<39,rec
    assert (after-lip)*direction>3,rec
    return rec
if __name__=='__main__':
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    try:
        data={'west':sample('west',4,6589,'W','S'),'east':sample('east',3,6943,'S','W')}
        (out/'short_retreat.json').write_text(json.dumps(data,indent=2))
        if 'baseline' not in sys.argv:
            for side,direction in (('west',1),('east',-1)):
                test=data[side]
                # Limit() preserves a closer contact within the last centimetre.
                # A re-approach must reach the lip without crossing into the void.
                advance=direction*(test['returned']-test['blocked'])
                assert -.005<=advance<1.,test
    finally:
        speed(1.);press('Zero')
        py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(False)')
