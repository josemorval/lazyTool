"""lazyTool stdio MCP. Only connects to a local editor owned by this user."""
import ctypes
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import threading
import time

from mcp.server.fastmcp import FastMCP, Image
import numpy as np
from PIL import Image as Bitmap
import pywintypes
import win32file
import win32pipe

mcp = FastMCP("lazyTool", log_level="WARNING", instructions=(
    "Use list_instances and get_graph first. Pass the editor pid and the latest revision "
    "to edit. Use apply_edits for one undoable batch. Changes stay unsaved in the editor."
))
ROOT = Path(__file__).resolve().parents[2]
PREFIX = "lazytool-v1-"
PIPE = "\\\\.\\pipe\\"
LOCK = threading.Lock()


@mcp.tool()
def list_instances() -> list[int]:
    """List local lazyTool editor process IDs with MCP enabled."""
    return sorted(int(name[len(PREFIX):]) for name in os.listdir(PIPE)
                  if name.startswith(PREFIX) and name[len(PREFIX):].isdigit())


@mcp.tool()
def launch_editor() -> dict:
    """Open another lazyTool editor with the default template. Never replaces an open project."""
    exe = ROOT / "build" / "lazytool.exe"
    proc = subprocess.Popen([str(exe)], cwd=ROOT, stdin=subprocess.DEVNULL,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(300):
        if proc.pid in list_instances():
            return {"pid": proc.pid}
        if proc.poll() is not None:
            raise RuntimeError(f"Editor exited with code {proc.returncode}")
        time.sleep(.1)
    raise RuntimeError(f"Editor {proc.pid} launched but is not ready yet.")


def exchange(pid, tool, **args):
    with LOCK:
        if pid is None:
            instances = list_instances()
            if len(instances) != 1:
                raise RuntimeError(f"Open an editor or specify its pid. Available: {instances}")
            pid = instances[0]
        if pid <= 0:
            raise ValueError("Invalid process ID")
        packet = json.dumps(dict(tool=tool, **args), allow_nan=False, ensure_ascii=False).encode()
        if len(packet) > 1048576:
            raise ValueError("Request exceeds 1 MiB")
        name = PIPE + PREFIX + str(pid)
        deadline = time.monotonic() + 8
        while True:
            try:
                pipe = win32file.CreateFile(name, 0xC0000000, 0, None, 3,
                                           0x00100000, None)  # SECURITY_SQOS_PRESENT, anonymous
                break
            except pywintypes.error as exc:
                if exc.winerror not in (2, 231) or time.monotonic() > deadline:
                    raise RuntimeError("Editor unavailable. Restore its window and enable View > Local MCP.") from exc
                time.sleep(.04)
        try:
            actual = ctypes.c_ulong()
            if not ctypes.windll.kernel32.GetNamedPipeServerProcessId(
                    ctypes.c_void_p(int(pipe)), ctypes.byref(actual)) or actual.value != pid:
                raise RuntimeError("Editor process ID mismatch")
            win32file.WriteFile(pipe, struct.pack("<I", len(packet)) + packet)
            deadline = time.monotonic() + 90

            def receive(length):
                data = bytearray()
                while len(data) < length:
                    if time.monotonic() > deadline:
                        raise TimeoutError("Editor timeout. Check the revision before retrying an edit.")
                    available = win32pipe.PeekNamedPipe(pipe, 0)[1]
                    if not available:
                        time.sleep(.008)
                        continue
                    data.extend(win32file.ReadFile(pipe, min(available, length-len(data)))[1])
                return bytes(data)

            length, = struct.unpack("<I", receive(4))
            if length > 68*1024*1024:
                raise RuntimeError("Oversized response")
            body = receive(length)
        finally:
            pipe.Close()
    if body.startswith(b"RGBA "):
        return body
    result = json.loads(body)
    if "error" in result:
        raise RuntimeError(result["error"])
    return result


@mcp.tool()
def get_project(pid: int | None = None) -> dict:
    """Inspect playhead, duration, selection, free camera, revision and unsaved state."""
    return exchange(pid, "project")


@mcp.tool()
def get_graph(pid: int | None = None) -> dict:
    """Read GPU and post stacks, camera keys, event names, supported operator types and revision."""
    return exchange(pid, "graph")


@mcp.tool()
def get_node(cell: str, pid: int | None = None) -> dict:
    """Read an operator, including editable HLSL, arguments and event definition."""
    return exchange(pid, "node", cell=cell.upper())


@mcp.tool()
def get_gpu_profile(pid: int | None = None) -> dict:
    """Collect GPU timestamps in milliseconds. Post processing is reported as one stack."""
    for attempt in range(20):
        result = exchange(pid, "profile")
        if result["samples"]:
            return result
        time.sleep(.1)
    raise RuntimeError("No GPU timestamps yet")


@mcp.tool()
def get_errors(pid: int | None = None) -> dict:
    """Return current graph errors and diagnostics for the last rejected shader edit."""
    return exchange(pid, "errors")


@mcp.tool()
def apply_edits(pid: int, revision: int, edits: list[dict]) -> dict:
    """Apply one validated undoable batch to the live project. No disk save.
    Each edit has op (create/update/delete) and cell (A1-H32, camera K1-K512).
    Create requires type from get_graph. Optional fields: name, resource, count,
    args and aim (four numbers each), bypass, shader, ease (camera: 0 hold, 1 linear, 2 smooth).
    Example: [{"op":"create","cell":"B6","type":"Filter","shader":"return color * .8;"}].
    For Camera, count is time in milliseconds. Use a fresh graph revision.
    """
    return exchange(pid, "edit", revision=revision, edits=edits)


@mcp.tool()
def create_node(pid: int, revision: int, cell: str, operator: str, name: str = "") -> dict:
    """Create a single node in an empty cell. Use apply_edits for linked nodes."""
    return apply_edits(pid, revision, [dict(op="create", cell=cell.upper(), type=operator, name=name)])


@mcp.tool()
def edit_shader(pid: int, revision: int, cell: str, shader: str) -> dict:
    """Compile and replace the full HLSL source. A compile error leaves the graph untouched."""
    return apply_edits(pid, revision, [dict(op="update", cell=cell.upper(), shader=shader)])


@mcp.tool()
def set_parameter(pid: int, revision: int, cell: str, index: int, value: float, vector: str = "args") -> dict:
    """Change one numeric lane (0..3) of args or aim, preserving the other values."""
    if vector not in ("args", "aim") or index not in range(4):
        raise ValueError("Use args or aim and index 0..3")
    node = get_node(cell, pid)
    if node["revision"] != revision:
        raise ValueError("Document changed. Read the graph again.")
    node[vector][index] = value
    return apply_edits(pid, revision, [{"op":"update", "cell":cell.upper(), vector:node[vector]}])


@mcp.tool()
def set_time(seconds: float, playing: bool = False, pid: int | None = None) -> dict:
    """Seek and pause, or start playback at the requested time."""
    return exchange(pid, "time", seconds=seconds, playing=playing)


@mcp.tool()
def set_camera(args: list[float] | None = None, aim: list[float] | None = None,
               pid: int | None = None) -> dict:
    """Preview a free view without editing keys. args=[radius, azimuth radians, height, lens],
    aim=[x,y,z,focus offset]. Omit both to return to the animated shot."""
    if args is None and aim is None:
        return exchange(pid, "camera")
    if args is None or aim is None:
        raise ValueError("Provide both args and aim")
    return exchange(pid, "camera", args=args, aim=aim)


@mcp.tool()
def get_viewport(cell: str | None = None, width: int = 960, pid: int | None = None) -> Image:
    """Capture a PNG without UI. Optionally select an individual image-producing grid node."""
    if not 64 <= width <= 4096:
        raise ValueError("Width must be 64..4096")
    data = exchange(pid, "capture", **({"cell":cell.upper()} if cell else {}))
    header, pixels = data.split(b"\n", 1)
    _, w, h = header.split()
    rgb = np.frombuffer(pixels, dtype="<f2").reshape(int(h), int(w), 4)[:, :, :3]
    bitmap = Bitmap.fromarray((np.nan_to_num(rgb).clip(0, 1)*255).astype("uint8"))
    bitmap.thumbnail((width, 4096), Bitmap.Resampling.LANCZOS)
    buf = io.BytesIO()
    bitmap.save(buf, format="PNG")
    return Image(data=buf.getvalue(), format="png")


@mcp.tool()
def undo(pid: int, revision: int) -> dict:
    """Undo one editor history entry, including a complete MCP batch."""
    return exchange(pid, "undo", revision=revision)


@mcp.tool()
def redo(pid: int, revision: int) -> dict:
    """Redo one editor history entry."""
    return exchange(pid, "redo", revision=revision)


if __name__ == "__main__":
    mcp.run(transport="stdio")
