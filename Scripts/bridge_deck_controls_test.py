"""PIE checks for the standing camera and incompatible actions on the deck."""
import json
import math
import sys
import time

from bridge_live import capture, out, press, py
from bridge_motion_test import scene, speed
from bridge_wrap_test import command, report


def sample():
    return json.loads(py(scene + """
origin=p.get_actor_location()
eye=p.get_component_by_class(u.CameraComponent).get_world_location()
__result__=json.dumps(dict(t=u.GameplayStatics.get_time_seconds(w),
    position=[origin.x,origin.y,origin.z],eye=eye.z-origin.z,
    third=meshes['TPBodyMesh'].is_visible()))
"""))


def on_deck():
    speed(1.)
    command('TravelAt 8575 4')
    time.sleep(.25)
    if not sample()['third']:
        press('V')
    press('W',.54)
    time.sleep(.65)
    pose=sample()
    assert pose['third'] and pose['position'][0]>8600,pose
    return pose


def injury():
    on_deck()
    for _ in range(38):
        stock,hp,_,active=report()
        if 0<hp<100 and stock==2 and not active:
            return
        time.sleep(.12)
        command('WrapInterrupt')
    raise AssertionError('No injured standing pose')


def check_camera():
    before=on_deck()
    speed(.12)
    press('V',.08)
    time.sleep(.12)
    first=sample()
    assert not first['third']
    capture('return_to_first')
    speed(1.)
    time.sleep(.92)
    steady=sample()
    capture('settled_eye')
    return dict(third=before,first=first,steady=steady,
                dip_cm=round(steady['eye']-first['eye'],3))


def check_jump(wrap_first):
    injury()
    speed(.34)
    first,second=('H','SpaceBar') if wrap_first else ('SpaceBar','H')
    before=sample()
    press(first,.08)
    time.sleep(.45)
    start=sample()
    initial=report()
    press(second,.08)
    time.sleep(.48)
    during=sample()
    active=report()
    capture('during_wrap' if wrap_first else 'during_jump')
    speed(1.)
    time.sleep(2.13)
    final=sample()
    end=report()
    return dict(start=before,first=start,second=during,settled=final,initial=initial,
                active=active,end=end,travel_cm=round(math.dist(before['position'],during['position']),3))


def verify(data):
    eye=data['camera']
    assert abs(eye['dip_cm'])<.5 and abs(eye['steady']['eye']-152.)<.01,eye
    wrap=data['wrap_first']
    assert wrap['initial'][3] and wrap['active'][3] and wrap['travel_cm']<.05,wrap
    assert wrap['active'][0]==2 and wrap['end'][0]==1 and not wrap['end'][3],wrap
    jump=data['jump_first']
    assert not jump['initial'][3] and not jump['active'][3] and jump['travel_cm']>35,jump
    assert jump['end'][0]==2 and not jump['end'][3],jump
    assert math.dist(jump['start']['position'],jump['settled']['position'])<.05,jump


if __name__=='__main__':
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    data={}
    try:
        for name,run in [('camera',check_camera),('wrap_first',lambda:check_jump(True)),
                         ('jump_first',lambda:check_jump(False))]:
            data[name]=result=run()
            (out/'deck_controls.json').write_text(json.dumps(data,indent=2))
            print(name,result.get('dip_cm',result.get('travel_cm')),result.get('active'),result.get('end'),flush=True)
        if '--baseline' not in sys.argv:
            verify(data)
    finally:
        speed(1.)
        press('Zero')
        if sample()['third']:
            press('V')
        py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(False)')
