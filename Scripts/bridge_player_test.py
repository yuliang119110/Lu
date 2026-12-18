"""PIE, standing / rising / full body bandaging. Run bridge_live.py start first."""
from bridge_live import py,press,out,capture
from bridge_wrap_test import command,report
from bridge_motion_test import scene,speed
import time,math,json,sys
def probe():
    return json.loads(py(scene+"""
def xyz(v):return [round(q,4) for q in (v.x,v.y,v.z)]
m=meshes['TPBodyMesh']
cloth=meshes['TPBodyGauze']
weights=[cloth.get_morph_target('Gauze%03d'%i) for i in range(122)]
keys=['pelvis','spine_01','head','L_Hand','R_Hand','L_LowerArm','R_LowerArm','foot_l','foot_r']
__result__=json.dumps(dict(actor=xyz(p.get_actor_location()),id=p.get_name(),visible=m.is_visible(),cloth=cloth.is_visible(),
    total=sum(weights),key=sum(i*x for i,x in enumerate(weights)),
    first=[meshes[n+'Grip'].is_visible()for n in ['Left','Right']],
    pose={n:xyz(m.get_socket_transform(n,u.RelativeTransformSpace.RTS_COMPONENT).translation) for n in keys},
    world={n:xyz(m.get_socket_location(n)) for n in keys}))
"""))
def checked(label):
    q=probe()
    P=q['pose']
    gap=math.dist(P['pelvis'],P['spine_01'])
    print(label,q['actor'][:2],q['cloth'],round(q['key'],2),round(P['pelvis'][2],2),round(gap,2))
    samples[label]=q
    (out/'checks.json').write_text(json.dumps(samples,indent=1))
    capture(label)
    assert 7.3<gap<10.0,(label,gap)
    assert q['visible'] and not any(q['first']),label
    return q
def begin():
    speed(1)
    press('Zero');time.sleep(.44)
    if not probe()['visible']:press('V');time.sleep(.38)
def interrupted():
    begin()
    command('WrapInterrupt');time.sleep(.58)
    before=checked('before')
    speed(.21)
    press('H',.14)
    time.sleep(3)
    wind=checked('wind')
    assert wind['cloth'] and 2<wind['key']<55 and abs(wind['total']-1)<.001
    command('WrapInterrupt');speed(1)
    time.sleep(.58)
    after=checked('interrupt')
    stock,hp,timer,active=report()
    assert not after['cloth'] and not after['total'] and not active and stock==2
    assert hp<88.48
    for n in ['L_Hand','R_Hand']:
        assert math.dist(after['world'][n],before['world'][n])<.25
    press('H');time.sleep(2.4)
    done=checked('complete')
    stock,hp,timer,active=report()
    assert hp==100 and stock==1 and not active and not done['cloth'] and not done['total']
def rise():
    begin()
    command('TravelAt 8445 4')
    time.sleep(.45)
    low=checked('crouch')
    assert 23<low['pose']['pelvis'][2]<33
    press('W',.49);time.sleep(.22)
    mid=checked('push')
    assert 32<mid['pose']['pelvis'][2]<76
    press('S',.59);time.sleep(.27)
    back=checked('return')
    assert back['pose']['pelvis'][2]<32
    press('W',1.42);time.sleep(.35)
    stand=checked('standing')
    assert 80<stand['pose']['pelvis'][2]<84 and 132<stand['pose']['head'][2]<159
    rest=[stand]
    for _ in range(3):
        time.sleep(.095)
        rest.append(probe())
    motion={k:max(math.dist(a['world'][k],b['world'][k]) for a in rest for b in rest)
            for k in ['head','foot_l','foot_r']}
    print('Standing offsets in cm',motion)
    (out/'idle_motion.json').write_text(json.dumps(motion,indent=2))
    assert motion['head']>.01 and max(motion['foot_l'],motion['foot_r'])<.05,motion
    press('W',.6);time.sleep(.35)
    still=checked('stopped')
    assert 80<still['pose']['pelvis'][2]<84 and still['actor'][0]-stand['actor'][0]>156
    standing_wrap()

def standing_wrap():
    # Exercise a second injury after taking a firm stance. Repeat every case,
    # never select a successful take to mask an interrupted or stalled attempt.
    attempts=[]
    for n in range(5 if 'repeat_standing' in sys.argv else 1):
        begin()
        command('TravelAt 8575 4')
        time.sleep(.35)
        press('W',.55)
        time.sleep(.32)
        assert 80<probe()['pose']['pelvis'][2]<84
        # Keep the game clock at normal speed while waiting for the initial
        # injured pose. Start the slower sampling clock only for the animation.
        for _ in range(32):
            stock,hp,_,active=report()
            if hp<100:break
            time.sleep(.13);command('WrapInterrupt')
        assert 0<hp<100 and stock==2 and not active
        speed(.22)
        press('H',.12);time.sleep(2.2)
        wound=checked('standing_wrap')
        assert wound['cloth'] and 61<=wound['key']<=121 and abs(wound['total']-1)<.001
        # This forward input must not advance the player while the wrap is in progress.
        press('W',.24)
        for _ in range(8):
            current,mid,progress,on=report()
            if mid<hp:break
            time.sleep(.09);command('WrapInterrupt')
        pos=probe()
        assert abs(pos['actor'][0]-wound['actor'][0])<.2
        assert 0<mid<hp and current==stock and on and 0<progress<1,(hp,mid,current,progress,on)
        assert pos['cloth'] and pos['key']>wound['key']
        speed(1.);time.sleep(1.94)
        after=checked('standing_after')
        left,health,_,busy=report()
        assert not busy and not after['cloth'] and after['total']==0.
        attempts.append(dict(hp=hp,during=mid,after=health,stock=stock,left=left,key=wound['key'],
            cloth=wound['cloth'],active_after_hit=on,progress=progress,advance=pos['actor'][0]-wound['actor'][0]))
        (out/'standing_dress.json').write_text(json.dumps(attempts,indent=2))
        assert left==stock-1,attempts
        if 'repeat_standing' in sys.argv:
            for tag in ['standing_wrap','standing_after']:
                (out/(tag+'.png')).replace(out/(tag+'_'+str(n)+'.png'))
    press('Zero');time.sleep(.45)
    assert report()==(2.,100.,0.,0.)
if __name__=='__main__':
    samples={}
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    try:
        for name in (sys.argv[1:] or ['interrupted','rise']):
            if name=='repeat_standing':standing_wrap()
            else:globals()[name]()
    finally:
        speed(1)
        py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(False)')
