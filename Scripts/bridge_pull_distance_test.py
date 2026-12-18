"""Run in PIE. Change the simulation frame interval without setting a global FPS cap."""
import json
import statistics
import sys
import time

from bridge_live import out, press, py
from bridge_motion_test import scene, speed


def sample():
    return json.loads(py(scene+"""
__result__=json.dumps([p.get_actor_location().x,u.GameplayStatics.get_time_seconds(w),
    u.GameplayStatics.get_world_delta_seconds(w)])
"""))


if __name__=='__main__':
    readings=[]
    try:
        for scale in (1.8,1.,.48):
            speed(1.)
            press('Zero')
            time.sleep(.27)
            speed(scale)
            time.sleep(.17)
            begin=sample()
            assert abs(begin[0]-264.)<.01
            press('Q',.12)
            values=[]
            while True:
                time.sleep(.10)
                pos,t,dt=sample()
                values.append(dt)
                if t-begin[1]>2.76:
                    break
                assert len(values)<100
            row=dict(scale=scale,game_frame_median_ms=round(1000*statistics.median(values),3),
                     time=t-begin[1],advance_cm=round(pos-begin[0],4))
            readings.append(row)
            print(row,flush=True)
            (out/'pull_distance.json').write_text(json.dumps(readings,indent=2))
    finally:
        speed(1.)
        press('Zero')
    assert max(r['game_frame_median_ms'] for r in readings)>2*min(r['game_frame_median_ms'] for r in readings)
    if '--baseline' not in sys.argv:
        assert all(abs(row['advance_cm']-18.5219)<.04 for row in readings)
