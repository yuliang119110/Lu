"""在已启动的 UE 5.9 编辑器中执行增量检查或 PIE 截图。"""
from pathlib import Path
import os, sys, base64, time
from mcp_client_helper import UnrealMCPClient
out=Path(__file__).resolve().parents[3]/'models/previews'/os.getenv('LUDING_QA','verification14')
out.mkdir(exist_ok=True,parents=True)
port=int(os.environ.get("LUDING_MCP_PORT",8000))
cli=UnrealMCPClient(f"http://127.0.0.1:{port}/mcp")
cli.connect()
def call(name,args=None):
    t,n=name.rsplit('.',1)
    # 仅对编辑器明确声明未执行的请求重试，避免输入重复触发。
    for retry in range(12):
        result=cli.call_mcp_tool('call_tool',dict(toolset_name=t,tool_name=n,arguments=args or {}),timeout=180)
        blocks = result.get('result',{}).get('content') or []
        if not any('This call made no changes' in b.get('text','') for b in blocks):break
        time.sleep(1)
    r=result.get('result',{})
    if 'error' in result or r.get("isError"):raise RuntimeError(str(result)[:2200])
    return r
def py(code):
    prefix='editor_toolset.toolsets.python_scripting.PythonScriptingTools.'
    call(prefix+'read_me')
    r=call(prefix+'execute_python',{'script':{'content':code,'language':'Python'}})
    return r.get('structuredContent',{}).get('returnValue', '')
def press(key,dur=.06):
    return call('InputToolset.InputToolset.ApplyInput',dict(request=dict(entries=[dict(key=dict(keyName=key),value=dict(x=1.,y=0.,z=0.))],durationSeconds=dur)))
def capture(name):
    prefix='SceneCaptureToolset.SceneCaptureToolset.'
    worlds=call(prefix+'ListWorlds')['structuredContent']['returnValue']
    world=next(w['world'] for w in worlds if w['worldType']=='PIE')
    r=call(prefix+'CaptureGameViewport',{'world':world,'maxResolution':1920})
    data=next(c['data'] for c in r['content'] if c.get('type')=='image')
    (out/(name+'.png')).write_bytes(base64.b64decode(data))
    print(name)
if __name__=='__main__':
    for a in sys.argv[1:]:
        if a=='stop':call('EditorToolset.EditorAppToolset.StopPIE')
        elif a=='start':
            call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
            time.sleep(1)
        elif a.endswith('.py'):print(py(Path(a).read_text()))
        elif a.startswith('+'):time.sleep(float(a[1:]))
        elif a.startswith('@'):capture(a[1:])
        elif a.startswith('='):print(py(a[1:]))
        else:
            k,_,dur=a.partition(':')
            press(k,float(dur or '.05'))
