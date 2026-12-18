"""PIE 中断和完成包扎。读取场景真实手模、蒙皮形态与 HUD 快照。"""
from bridge_motion_test import scene,speed
from bridge_live import py,press,call,capture,out
from time import sleep
from pathlib import Path
import json,sys,os
log=Path(os.environ.get("LUDING_LOG",Path.home()/"Library/Logs/Unreal Engine/LudingBridge1935Editor/LudingBridge1935.log"))
def command(cmd):
    py(scene+f"u.SystemLibrary.execute_console_command(w,'Bridge.Test.{cmd}')")
def report():
    start=log.stat().st_size
    command("WrapReport")
    for _ in range(50):
        with log.open('rb') as stream:
            stream.seek(start)
            rows=[l for l in stream.read().decode(errors='ignore').splitlines() if 'WrapTestReport ' in l]
        if rows:break
        sleep(.1)
    assert rows,'没有读取到当次 HUD 报告'
    stock,hp,timer,active=map(float,rows[-1].split('WrapTestReport ')[-1].split())
    print('HUD',stock,hp,timer,active,flush=True)
    return stock,hp,timer,active
def pose():
    row=json.loads(py(scene+"""
l,r=meshes['LeftGrip'],meshes['RightGrip']
wind=[l.get_morph_target('Wind%02d'%n) for n in range(61)]
bends=[r.get_morph_target('Elbow%02d'%n) for n in range(61)]
def xyz(v):return [round(q,3) for q in (v.x,v.y,v.z)]
def role(m):return m.get_editor_property('skeletal_mesh_asset').get_name()
__result__=json.dumps(dict(time=u.GameplayStatics.get_time_seconds(w),models=[role(l),role(r)],
    grips=[xyz(m.get_world_location()) for m in [l,r]],cloth=sum(wind),frame=sum(n*v for n,v in enumerate(wind)),
    bent=sum(bends),roll=r.get_morph_target('ShowGauze'),dressed=sum(l.get_morph_target('Wrap%02d'%i) for i in range(10))))
"""))
    print(row,flush=True)
    with (out/'wrap.jsonl').open('a') as f:print(json.dumps(row),file=f)
    return row
def clasp(r):
    assert r['models']==['SK_ClaspL','SK_ClaspR'] and not r['cloth'] and not r['roll'],r
def wrapping(r):
    assert r['models']==['SK_BandageL','SK_BandageR'],r
    assert abs(r['cloth']-1)<.001 and abs(r['bent']-1)<.001 and r['roll']==1
def reset():
    press('Zero')
    sleep(.55)
    assert report()==(2,100,0,0)
    command('WrapInterrupt')
    sleep(1.05)
    stock,hp,t,active=report()
    assert stock==2 and hp<100 and not active
    return hp
if __name__=='__main__':
    if 'current' not in sys.argv:
        call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
        sleep(2)
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    speed(1)
    (out/'wrap.jsonl').write_text('')
    hp=reset()
    try:
        speed(.15)
        press('H')
        sleep(3.5)
        active=pose()
        wrapping(active)
        capture('before_interrupt')
        command('WrapInterrupt')
        interrupted=pose()
        if interrupted['models'][0]=='SK_BandageL':
            wrapping(interrupted)
            assert interrupted['frame']>=active['frame']
        capture('interrupt')
    finally:speed(1.)
    sleep(.65)
    r=pose()
    clasp(r)
    assert not r['dressed']
    stock,after,t,active=report()
    assert stock==2 and after<hp and not active
    capture('returned')
    reset()
    try:
        speed(.095)
        press('OculusTouch_Left_X_Click')
        sleep(4.)
        frames=[]
        for i in range(21):
            r=pose()
            if not r['models'][0]=='SK_BandageL':
                if frames:break
                sleep(.4)
                continue
            wrapping(r)
            frames.append(r['frame'])
            capture(f'wind_{i:02}')
            sleep(.27)
        assert len(frames)>=4 and frames==sorted(frames) and max(frames)>45
    finally:speed(1.)
    sleep(.85)
    r=pose()
    clasp(r)
    assert abs(r['dressed']-10)<.001
    stock,hp,t,active=report()
    assert stock==1 and hp==100 and not active
    capture('success')
    press('Zero')
    sleep(.55)
    r=pose()
    clasp(r)
    assert not r['dressed'] and report()==(2,100,0,0)
    capture('clean')
    print('包扎中断、库存、恢复抓索、包扎完成及重开通过')
