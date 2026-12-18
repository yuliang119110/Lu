"""核对同一落点在近景与全身两种视角的世界坐标。编辑器停止播放后启动本脚本。"""
from bridge_motion_test import scene,speed
from bridge_playtest import hold
from bridge_live import capture,py,call,press,out
from concurrent.futures import ThreadPoolExecutor
from time import sleep
import math,json
sample=scene+'''
def xyz(q):return [round(v,4) for v in (q.x,q.y,q.z)]
body=meshes['TPBodyMesh']
clip=p.get_editor_property('active_body_anim').get_name()
track={k:xyz(body.get_socket_location(k)) for k in ['L_UpperArm','L_LowerArm','L_Hand','R_UpperArm','R_LowerArm','R_Hand','MiddleC_L','MiddleC_R','IndexA_L','IndexA_R','foot_l','foot_r','calf_l','calf_r','pelvis','head']}
for k in ['LeftGrip','RightGrip']:
    m=meshes[k]
    track[k]=xyz(m.get_world_location())
track.update(seconds=u.GameplayStatics.get_time_seconds(w),actor=xyz(p.get_actor_location()),visible=body.is_visible(),base=xyz(body.get_world_location()),cls=body.get_class().get_name(),time=round(body.get_position(),4),rate=body.get_play_rate(),clip=clip)
__result__=json.dumps(track)
'''
def pose():
    result=json.loads(py(sample))
    for hand in ['L','R']:
        u,v,w=[result[hand+'_'+k] for k in ['UpperArm','LowerArm','Hand']]
        if result['visible']:
            ray=math.dist(w,result['IndexA_'+hand])
            finger=math.dist(w,result['MiddleC_'+hand])
            assert 6.<ray<14. and 6.<finger<27.,(hand,ray,finger)
        result[hand+'Length']=[round(math.dist(u,v),3),round(math.dist(v,w),3)]
    return result
def pair(name):
    sleep(.65)
    fp=pose()
    capture('fp_'+name)
    press('V')
    sleep(.5)
    tp=pose()
    capture('tp_'+name)
    assert not fp['visible'] and tp['visible']
    assert tp['cls']=='BridgeCrawlMesh'
    errors=[]
    for hand,side,k in [('L',-1,'LeftGrip'),('R',1,'RightGrip')]:
        x,y,z=fp[k]
        pitch=math.atan(math.sinh((x-5080)/52680))
        goal=[x-9.19496*math.cos(pitch)-10.64095*math.sin(pitch),y-.41338*side,z-9.19496*math.sin(pitch)+10.64095*math.cos(pitch)]
        errors.append(round(math.dist(tp[hand+'_Hand'],goal)*10,3))
    print(name,fp['actor'],[(m['clip'],m['rate'],m['time'],m['base'][0]) for m in (fp,tp)],errors,flush=True)
    pairs[name]=dict(fp=fp,tp=tp,error_mm=errors)
    (out/'pairs.json').write_text(json.dumps(pairs,indent=2))
    assert all(m['clip']=='Anim_BridgeCrawl' and m['rate']==0 for m in (fp,tp)),(name,'unexpected pose',errors)
    assert max(errors)<1.0,(name,errors)
    press('V')
    sleep(.2)
if __name__=='__main__':
    pairs={}
    call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
    sleep(2)
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    press('Zero')
    pair('initial')
    press('D')
    pair('right')
    press('S',.3)
    pair('retreat')
    press('A')
    press('W',1.1)
    pair('crawl')
    press('Zero')
    press('V')
    sleep(.5)
    speed(.047)
    with ThreadPoolExecutor(1) as pool:
        task=pool.submit(hold,'W',17.)
        frames=[]
        try:
            for i in range(22):
                sleep(.24)
                m=pose()
                frames.append(m)
                print(i,m['time'],m['L_Hand'],m['R_Hand'],m['LLength'],m['RLength'],flush=True)
                capture(f'move_{i:02}')
                if task.done() or m["actor"][0]>=350:break
        finally:
            try:task.result()
            finally:speed(1.)
    (out/'moving.json').write_text(json.dumps(frames,indent=2))
    # During the first half of the stride the left hand supports the body,
    # during the second half the right one stays on the same upright.
    speeds=[]
    for m,n in zip(frames,frames[1:]):
        if m["actor"][0]>264.1 and n["seconds"]>m["seconds"]:
            speeds.append((n['actor'][0]-m['actor'][0])/(n['seconds']-m['seconds']))
    print('匀速推进（厘米/秒）',speeds,flush=True)
    assert len(speeds)>3 and max(abs(v-162.8) for v in speeds)<1.,speeds
    for side,lo,hi in [('L',0,1),('R',1,2)]:
        support=[m[side+'_Hand'] for m in frames if lo<=m['time']<hi and m['actor'][0]<330]
        assert len(support)>1,(side,len(support))
        assert max(math.dist(support[0],p) for p in support)<.1,(side,support)
    sleep(.7)
    capture('stopped')
    press('V')
    sleep(.4)
    capture('fp_back')
