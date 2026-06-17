"""
Parallel Dijkstra — Web Backend
--------------------------------
Flask server that compiles the real dijkstra_parallel.cpp (OpenMP + SQLite)
"""

import os
import platform
import re
import sqlite3
import subprocess
from pathlib import Path

from flask import Flask, jsonify, request, send_from_directory

BASE_DIR = Path(__file__).resolve().parent
IS_WINDOWS = platform.system() == "Windows"
BINARY_PATH = BASE_DIR / ("dijkstra_parallel.exe" if IS_WINDOWS else "dijkstra_parallel")
CPP_PATH = BASE_DIR / "dijkstra_parallel.cpp"
DB_PATH = BASE_DIR / "graph.db"

app = Flask(__name__, static_folder="static", static_url_path="")

_build_error = None


def ensure_binary():
    """Compile dijkstra_parallel.cpp if needed."""
    global _build_error
    try:
        if BINARY_PATH.exists() and BINARY_PATH.stat().st_mtime >= CPP_PATH.stat().st_mtime:
            return

        if IS_WINDOWS:
            cmd = ["g++", str(CPP_PATH), "-I.", "-L.", "-lsqlite3", "-fopenmp", "-O2", "-static", "-o", str(BINARY_PATH)]
        else:
            cmd = ["g++", str(CPP_PATH), "-O2", "-fopenmp", "-lsqlite3", "-o", str(BINARY_PATH)]

        print(f"[build] compiling: {' '.join(cmd)}")
        result = subprocess.run(cmd, cwd=str(BASE_DIR), capture_output=True, text=True, timeout=180)
        
        if result.returncode != 0:
            _build_error = "g++ compilation failed:\n" + result.stderr
            print("[build] FAILED")
        else:
            _build_error = None
            print("[build] success ->", BINARY_PATH.name)
    except Exception as exc:
        _build_error = f"Build error: {exc}"
        print("[build] FAILED:", _build_error)


def read_graph_info():
    conn = sqlite3.connect(str(DB_PATH))
    cur = conn.cursor()
    cur.execute("SELECT COUNT(*) FROM nodes")
    nodes = cur.fetchone()[0]
    cur.execute("SELECT COUNT(*) FROM edges")
    edges = cur.fetchone()[0]
    conn.close()
    return nodes, edges


def parse_output(output: str):
    data = {"raw": output}
    m = re.search(r"Graph:\s*(\d+) nodes,\s*(\d+) edges", output)
    if m:
        data["graph_nodes"] = int(m.group(1))
        data["graph_edges"] = int(m.group(2))

    m = re.search(r"Serial time\s*:\s*([\d.]+) s", output)
    if m:
        data["serial_time"] = float(m.group(1))

    m = re.search(r"Parallel time:\s*([\d.]+) s\s*\((\d+) threads?\)", output)
    if m:
        data["parallel_time"] = float(m.group(1))
        data["threads_used"] = int(m.group(2))

    m = re.search(r"Speedup\s*:\s*([\d.]+)x", output)
    if m:
        data["speedup"] = float(m.group(1))

    m = re.search(r"Verification\s*:\s*(PASSED|FAILED)", output)
    if m:
        data["verification"] = m.group(1)

    if "No path found" in output:
        data["path"] = None
        data["cost"] = None
    else:
        m = re.search(r"Path:\s*([0-9\->\s]+?)\s*\n\s*Total cost:\s*(\d+)", output)
        if m:
            nodes_str = m.group(1)
            data["path"] = [int(x) for x in re.findall(r"\d+", nodes_str)]
            data["cost"] = int(m.group(2))

    scal = []
    for tm in re.finditer(r"^(\d+)\s+([\d.]+)\s+([\d.]+)\s*x", output, re.MULTILINE):
        scal.append({
            "threads": int(tm.group(1)),
            "time": float(tm.group(2)),
            "speedup": float(tm.group(3)),
        })
    data["scalability"] = scal
    return data


@app.route("/")
def index():
    return send_from_directory(app.static_folder, "index.html")


@app.route("/api/info")
def api_info():
    try:
        nodes, edges = read_graph_info()
        return jsonify({"ok": True, "nodes": nodes, "edges": edges, "build_error": _build_error})
    except Exception as exc:
        return jsonify({"ok": False, "error": str(exc)}), 500


@app.route("/api/run", methods=["POST"])
def api_run():
    if _build_error:
        return jsonify({"ok": False, "error": _build_error}), 500
    if not BINARY_PATH.exists():
        return jsonify({"ok": False, "error": "Binary not built yet."}), 500

    body = request.get_json(force=True) or {}
    try:
        source = int(body.get("source", 0))
        destination = int(body.get("destination", 10))
        threads = int(body.get("threads", 0))
    except (TypeError, ValueError):
        return jsonify({"ok": False, "error": "Invalid parameters"}), 400

    if threads < 0:
        threads = 0

    cmd = [str(BINARY_PATH), str(destination), str(source), str(threads)]
    try:
        # Increased timeout for 5000 nodes
        result = subprocess.run(cmd, cwd=str(BASE_DIR), capture_output=True, text=True, timeout=180)
    except subprocess.TimeoutExpired:
        return jsonify({"ok": False, "error": "The program timed out. Graph is very large."}), 504
    except Exception as exc:
        return jsonify({"ok": False, "error": str(exc)}), 500

    if result.returncode != 0:
        return jsonify({"ok": False, "error": result.stderr or result.stdout}), 400

    parsed = parse_output(result.stdout)
    parsed["ok"] = True
    return jsonify(parsed)


# ==================== MAIN ====================
if __name__ == "__main__":
    ensure_binary()
    print("\nGraph database:", DB_PATH)
    print("Binary path   :", BINARY_PATH, "(built)" if BINARY_PATH.exists() else "(MISSING)")
    
    port = int(os.environ.get("PORT", 5000))
    print(f"\nStarting Flask app on 0.0.0.0:{port}")
    
    app.run(host="0.0.0.0", port=port, debug=False)