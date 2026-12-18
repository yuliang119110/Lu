"""Profile the actual Mac PIE game viewport with no capture/mesh polling during the sampled interval."""
from bridge_live import py,press,out
from bridge_motion_test import scene
from pathlib import Path
import gzip,csv,time,json,math,sys,statistics
path=Path(__file__).resolve().parents[1]/'Saved/Profiling/CSV'
def request(text):
    py(scene+f"u.SystemLibrary.execute_console_command(w,{text!r})")
def summary(q):
    values=sorted(q)
    return dict(median=round(statistics.median(values),3),p95=round(values[int(.95*len(q))],3),avg=round(sum(values)/len(q),3))
def position():
    return json.loads(py(scene+"""
__result__=json.dumps(dict(x=p.get_actor_location().x,visible=meshes['TPBodyMesh'].is_visible(),pace=u.GameplayStatics.get_global_time_dilation(w)))
"""))
def profile(label):
    press('Zero')
    third=label=='third'
    time.sleep(.55)
    if position()['visible']!=third:press('V')
    time.sleep(1.2)
    before=position()
    assert before['visible']==third and before['pace']==1.
    prefix='bridge_'+label+'_'+str(time.time_ns())
    request('CsvProfile STARTFILE='+prefix)
    request('CsvProfile FRAMES=168')
    press('W',5.3)
    after=position()
    assert after['x']>before['x']+340
    end=time.monotonic()+25
    while time.monotonic()<end:
        candidates=list(path.glob(prefix+'.csv*'))
        if candidates and candidates[0].stat().st_size>1800:
            f=candidates[0]
            try:
                with (gzip.open if f.suffix=='.gz' else open)(f,'rt',encoding='utf-8-sig',errors='replace') as io:
                    rows=list(csv.reader(io))
            except EOFError:
                rows=[]
            if len(rows)>=169:break
        time.sleep(.4)
    else:raise AssertionError('UE did not finish the CSV capture')
    stats={};count=0
    for i,key in enumerate(rows[0]):
        if key.lower() not in ('frametime','gamethreadtime','renderthreadtime','gputime','rhithreadtime','drawcalls','triangles'):continue
        vals=[]
        for row in rows[5:169]:
            try: val=float(row[i])
            except (ValueError,IndexError):continue
            if math.isfinite(val):vals.append(val)
        if vals:stats[key]=summary(vals)
        if key=='FrameTime':count=len(vals)
    assert 'FrameTime' in stats,rows[0][:20]
    assert count==164
    result=dict(before=before,after=after,source=f.name,frames=count,metrics=stats)
    print(label,result,flush=True)
    (out/(label+'.json')).write_text(json.dumps(result,indent=2))
if __name__=='__main__':
    py(scene+'u.GameplayStatics.get_player_controller(w,0).set_ignore_look_input(True)')
    for name in sys.argv[1:] or ['first','third']:profile(name)
    press('Zero')
