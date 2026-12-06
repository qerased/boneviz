"""Integration checks against a real Assimp hierarchy and malformed inputs."""
import json
import pathlib
import subprocess
import sys
import tempfile

binary = pathlib.Path(sys.argv[1])
assert binary.is_file(), "headless report executable has not been built"
with tempfile.TemporaryDirectory() as directory:
    root = pathlib.Path(directory)
    asset = root / "fixture.gltf"
    asset.write_text(json.dumps({
        "asset": {"version": "2.0"}, "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "Pelvis", "children": [1]},
                  {"name": "Spine", "translation": [0, 1, 0]}],
    }))
    result = subprocess.run([str(binary), str(asset)], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr
    report = json.loads(result.stdout)
    row = report["files"][0]
    assert row["status"] == "ok"
    assert row["joints"] >= 2 and len(row["labels"]) == row["joints"]
    assert len(row["sha256"]) == 64
    assert row["accuracy"] is None, "no GT means no measured accuracy"
    missing = root / "missing.fbx"
    result = subprocess.run([str(binary), str(asset), str(missing)], capture_output=True, text=True)
    assert result.returncode == 1
    rows = json.loads(result.stdout)["files"]
    assert len(rows) == 2 and rows[1]["status"] == "error", "do not drop failed assets"
    result = subprocess.run([str(binary), "--samples", "1", str(asset)], capture_output=True)
    assert result.returncode == 2, "reject invalid sampling configuration"
    result = subprocess.run([str(binary), "--clip", "8", str(asset)], capture_output=True)
    assert result.returncode == 1, "invalid requested clip must not silently become static"
    output = root / "report.json"
    result = subprocess.run([str(binary), "--output", str(output), str(asset)], capture_output=True)
    assert result.returncode == 0 and json.loads(output.read_text())["files"][0]["status"] == "ok"
    original = asset.read_bytes()
    result = subprocess.run([str(binary), "--output", str(asset), str(asset)], capture_output=True)
    assert result.returncode == 2, "report must never overwrite its source asset"
    assert asset.read_bytes() == original
    buffer = root / "animation.bin"
    buffer.write_bytes(b"1234")
    content = json.loads(asset.read_text())
    content["buffers"] = [{"uri": "animation.bin", "byteLength": 4}]
    asset.write_text(json.dumps(content))
    result = subprocess.run([str(binary), "--output", str(buffer), str(asset)], capture_output=True)
    assert result.returncode == 2, "report must not overwrite external glTF dependencies"
    assert buffer.read_bytes() == b"1234"
    content["images"] = [{"uri": "https://example.invalid/image.png"}]
    asset.write_text(json.dumps(content))
    result = subprocess.run([str(binary), "--output", str(buffer), str(asset)], capture_output=True)
    assert result.returncode == 2, "incomplete dependency discovery must fail closed"
    assert buffer.read_bytes() == b"1234"
print("CLI: real import, errors, configuration, provenance and report passed")
