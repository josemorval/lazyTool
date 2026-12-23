from mcp import ClientSession,StdioServerParameters
from mcp.client.stdio import stdio_client
import sys, asyncio, json, base64, shutil, subprocess, time, os
from pathlib import Path
async def run(pid):
    server=StdioServerParameters(command=sys.executable,args=[str(Path('src/mcp/server.py').resolve())])
    async with stdio_client(server) as (r,w), ClientSession(r,w) as c:
        await c.initialize()
        print([t.name for t in (await c.list_tools()).tools])
        async def call(name,bad=False,**args):
            res=await c.call_tool(name,dict(pid=pid,**args))
            if bad:
                assert res.isError,name
                return
            assert not res.isError,str(res.content[0])[:300]
            block=res.content[0]
            if block.type=='image':return base64.b64decode(block.data)
            return json.loads(block.text)
        state=await call('get_project')
        assert state['path']=='.build-cache/mcp-test.project' and not state['dirty']
        print("GPU", await call("get_gpu_profile"))
        graph=await call('get_graph')
        rev=graph['revision']
        await call('set_time',seconds=3)
        await call('set_camera',args=[6,1,1,2],aim=[0,0,0,0])
        assert (await call('get_project'))['free_view']
        await call('set_camera')
        a=await call('get_viewport',width=480)
        source=(await call('get_node',cell='F2'))['shader']
        await call('edit_shader',bad=True,revision=rev,cell='F2',shader=source+'\ninvalid HLSL')
        assert (await call('get_errors'))['last_rejected_edit']
        assert (await call('get_project'))['revision']==rev
        assert a==await call('get_viewport',width=480)
        b=await call('apply_edits',revision=rev,edits=[dict(op='create',type='Frame',cell='H1',name='Test'),dict(op='update',cell='F2',shader=source.replace('.025,.68,2.4','3,.05,.01'))])
        await call('undo',bad=True,revision=rev)
        assert a!=await call('get_viewport',width=480)
        assert (await call('get_viewport',cell='F2',width=256)).startswith(b'\x89PNG')
        back=await call('undo',revision=b['revision'])
        assert not back['dirty']
        assert a==await call('get_viewport',width=480)
        x=await call('redo',revision=back['revision'])
        x=await call('undo',revision=x['revision'])
        x=await call('set_parameter',revision=x['revision'],cell='C3',index=0,value=.454)
        assert abs((await call('get_node',cell='C3'))['args'][0]-.454)<.001
        x=await call('undo',revision=x['revision'])
        assert not x['dirty']
        x=await call('create_node',revision=x['revision'],cell='H1',operator='Frame')
        assert (await call('get_node',cell='H1'))['type']=='Frame'
        assert not (await call('undo',revision=x['revision']))['dirty']
        print('MCP smoke OK')

if __name__ == "__main__":
    os.chdir(Path(__file__).resolve().parents[2])
    shutil.copyfile("samples/19 Spectrum - Shared bloom.project", ".build-cache/mcp-test.project")
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = subprocess.SW_HIDE
    editor = subprocess.Popen([sys.argv[1] if len(sys.argv)>1 else "build/lazytool.exe",
                               ".build-cache/mcp-test.project"], startupinfo=startup)
    try:
        asyncio.run(run(editor.pid))
    finally:
        if editor.poll() is None:
            editor.terminate()
        editor.wait()
