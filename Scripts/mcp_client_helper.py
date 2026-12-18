"""
连接当前已打开的 Unreal Engine 5.9 GUI 编辑器内置 MCP 服务 (http://127.0.0.1:8000/mcp)，
支持列出 toolsets、描述 tools 以及直接执行编辑器内 Python 脚本进行实时热改景与截图质检。
"""
import json
import sys
import urllib.error
import urllib.request

MCP_URL = "http://127.0.0.1:8000/mcp"


class UnrealMCPClient:
    def __init__(self, url=MCP_URL):
        self.url = url
        self.session_id = None
        self._req_id = 0

    def post(self, payload, timeout=30.0):
        data = json.dumps(payload).encode("utf-8")
        headers = {
            "Content-Type": "application/json",
            "Accept": "application/json, text/event-stream",
        }
        if self.session_id:
            headers["Mcp-Session-Id"] = self.session_id
        req = urllib.request.Request(self.url, data=data, headers=headers, method="POST")
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            hdrs = {k.lower(): v for k, v in resp.headers.items()}
            if "mcp-session-id" in hdrs:
                self.session_id = hdrs["mcp-session-id"]
            raw = resp.read().decode("utf-8", errors="replace").strip()
            if not raw:
                return None
            if raw.startswith("{") or raw.startswith("["):
                return json.loads(raw)
            parsed = None
            for line in raw.splitlines():
                if line.startswith("data:"):
                    chunk = line[len("data:") :].strip()
                    if chunk:
                        parsed = json.loads(chunk)
            return parsed

    def connect(self):
        self._req_id += 1
        res = self.post({
            "jsonrpc": "2.0",
            "id": self._req_id,
            "method": "initialize",
            "params": {
                "protocolVersion": "2025-11-25",
                "capabilities": {},
                "clientInfo": {"name": "luding1935-live-director", "version": "1.0"},
            },
        })
        try:
            self.post({"jsonrpc": "2.0", "method": "notifications/initialized", "params": {}})
        except Exception:
            pass
        return res

    def call_mcp_tool(self, name, arguments, timeout=60.0):
        self._req_id += 1
        return self.post({
            "jsonrpc": "2.0",
            "id": self._req_id,
            "method": "tools/call",
            "params": {"name": name, "arguments": arguments},
        }, timeout=timeout)


if __name__ == "__main__":
    cli = UnrealMCPClient()
    init = cli.connect()
    print("INIT:", json.dumps(init, ensure_ascii=False))
    ts = cli.call_mcp_tool("list_toolsets", {})
    print("TOOLSETS:", json.dumps(ts, ensure_ascii=False, indent=2))
    # Find python toolset
    py_desc = cli.call_mcp_tool("describe_toolsets", {"toolsets": ["PythonScriptPlugin.PythonScriptLibrary"]})
    print("PYTHON_DESC:", json.dumps(py_desc, ensure_ascii=False, indent=2))
