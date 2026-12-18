"""Reproduce a full traversal with ordinary keys at normal speed. No pose staging."""
from time import sleep,monotonic
from concurrent.futures import ThreadPoolExecutor
from bridge_live import press,capture,out
from bridge_playtest import hold
from bridge_route_test import inspect
from bridge_traverse_test import start
from bridge_wrap_test import report
import json

def run(dress_on_deck=False,jump_on_deck=False):
    press('Zero')
    sleep(.61)
    trace=[]
    count=0
    dressed=False
    jumped=False
    waits=0
    def point():
        v=inspect()
        v['stock'],v['hp'],v['progress'],v['active']=report()
        v['presses']=count
        trace.append(v)
        (out/'crossing.json').write_text(json.dumps(trace,indent=2))
        print(v['x'],v['y'],v['won'],v['hp'],count,flush=True)
        return v
    v=point()
    assert v['x']==264.
    press('D')
    sleep(.76)
    for i in range(42):
        v=point()
        if v['won']:
            capture('victory')
            assert v['x']>=10250. and count>20
            if dress_on_deck:assert dressed, 'No completed deck wrap in this run'
            if jump_on_deck:assert jumped, 'No running jump on the deck'
            press('Enter')
            sleep(.56)
            reset=point()
            assert abs(reset['x']-264.)<.01 and not reset['won']
            break
        if not v['hp']:
            press('Enter')
            sleep(.41)
            continue
        if v['x']<6589.5 and abs(v['y'])<18:
            press('D')
            sleep(.72)
        if v['x']>=8600:
            if dress_on_deck and not dressed and v['stock']>0:
                if v['hp']==100 and waits<10:
                    waits+=1
                    sleep(.52)
                    continue
                if 0<v['hp']<100:
                    press('H',.15)
                    sleep(.75)
                    mid=point()
                    if mid['hp']==0:continue
                    assert mid['active'] and mid['stock']==v['stock'] and abs(mid['x']-v['x'])<.5
                    sleep(1.37)
                    settled=point()
                    if settled['stock']==v['stock']-1:
                        assert not settled['active']
                        dressed=True
                    elif settled['hp']>0:
                        raise AssertionError(('Standing treatment did not finish',v,mid,settled))
                    continue
            if jump_on_deck and not jumped and v['x']<9300:
                from bridge_jump_test import pose
                from bridge_deck_controls_test import sample
                press('V',.09)
                sleep(.21)
                with ThreadPoolExecutor(1) as pool:
                    job=pool.submit(hold,'W',2.02)
                    sleep(.28)
                    press('SpaceBar',.08)
                    sleep(.30)
                    air=pose()
                    sleep(.62)
                    press('V',.09)
                    first=sample()
                    job.result()
                import math
                x,_,z=air['actor']
                floor=52680*(math.cosh((x-5080)/52680)-math.cosh(5080/52680))+6
                jumped=air['third'] and z-floor>55 and not first['third'] and first['eye']>151
                if jumped:
                    (out/'running_jump.json').write_text(json.dumps(dict(air=air,first=first,height=z-floor),indent=2))
                continue
            press('W',max(.55,min(4.8,(10310-v['x'])/360.)))
            continue
        if dress_on_deck and v['x']>=7840:
            press('W',(8600.-v['x'])/162.8+.43)
            continue
        stride=min(5.72,(8150.-v['x'])/260.) if dress_on_deck else 5.72
        with ThreadPoolExecutor(1) as pool:
            job=pool.submit(hold,'W',stride)
            sleep(.18)
            t=monotonic()
            while not job.done():
                if t>monotonic():sleep(t-monotonic())
                if job.done():break
                press('QE'[count%2],.075)
                count+=1
                t+=.39
                if t<monotonic()+.09:t=monotonic()+.28
            job.result()
    else:raise AssertionError('did not finish')
if __name__=='__main__':
    import sys
    start()
    run('dress' in sys.argv,'jump' in sys.argv)
