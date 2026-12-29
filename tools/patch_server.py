"""python tools/patch_server.py [--dir PATCHES_DIR] [--port 8765] [--version 1.0.1] [--build 101] [--notes "..."]

Local LAN OTA patch server for New 3DS Port Factory.
Serves tiny Luma3DS patches (code.bin + exheader.bin, ~2-10 MB) built from your own copies
directly to your New 3DS over local Wi-Fi — no FTP, no FBI, no 1-3 GB CIA reinstalls,
and no copyrighted binaries ever uploaded to public GitHub.

Directory layout under PATCHES_DIR (default: build/ota):
  build/ota/<game_id>/code.bin
  build/ota/<game_id>/exheader.bin   (optional)
  build/ota/<game_id>/meta.json      (optional: {"version": "1.0.1", "build": 101, "notes": "..."})

On your 3DS, create sdmc:/3ds/port_updater.txt containing:
  http://<YOUR_PC_LAN_IP>:8765/updates.json
"""
import argparse, hashlib, http.server, json, socket, socketserver, sys
from pathlib import Path

sys.stdout.reconfigure(encoding='utf-8')


def lan_ip():
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(('8.8.8.8', 80))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except OSError:
        return '127.0.0.1'


def sha256_file(p: Path):
    h = hashlib.sha256()
    with p.open('rb') as f:
        while True:
            b = f.read(65536)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def build_manifest(root: Path, base_url: str, def_ver: str, def_build: int, def_notes: str):
    ports = {}
    if root.is_dir():
        for d in sorted(root.iterdir()):
            if not d.is_dir():
                continue
            code = d / 'code.bin'
            if not code.is_file():
                continue
            meta = {}
            mf = d / 'meta.json'
            if mf.is_file():
                meta = json.loads(mf.read_text(encoding='utf-8'))
            exh = d / 'exheader.bin'
            entry = {
                'version': str(meta.get('version', def_ver)),
                'build': int(meta.get('build', def_build)),
                'notes': str(meta.get('notes', def_notes)),
                'code_url': f'{base_url}/patches/{d.name}/code.bin',
                'code_size': code.stat().st_size,
                'code_sha256': sha256_file(code),
                'exh_url': f'{base_url}/patches/{d.name}/exheader.bin' if exh.is_file() else '',
                'exh_size': exh.stat().st_size if exh.is_file() else 0,
                'exh_sha256': sha256_file(exh) if exh.is_file() else '',
            }
            ports[d.name] = entry
    return {
        'tool': 'New 3DS Port Factory',
        'ports': ports,
    }


def main():
    ap = argparse.ArgumentParser(description='Local LAN OTA Luma3DS patch server')
    ap.add_argument('--dir', default='build/ota', help='Folder with <game_id>/code.bin [+ exheader.bin]')
    ap.add_argument('--host', default='0.0.0.0', help='Bind address (default 0.0.0.0)')
    ap.add_argument('--port', type=int, default=8765, help='HTTP port (default 8765)')
    ap.add_argument('--advertise', default='', help='Override advertised host/IP in URLs')
    ap.add_argument('--version', default='1.0.1', help='Default patch version if meta.json absent')
    ap.add_argument('--build', type=int, default=101, help='Default build number if meta.json absent')
    ap.add_argument('--notes', default='OTA Luma3DS patch', help='Default changelog note')
    args = ap.parse_args()

    patch_dir = Path(args.dir).resolve()
    adv = args.advertise or lan_ip()
    base_url = f'http://{adv}:{args.port}'

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            if self.path == '/updates.json':
                data = json.dumps(
                    build_manifest(patch_dir, base_url, args.version, args.build, args.notes),
                    indent=2,
                ).encode('utf-8')
                self.send_response(200)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return
            if self.path.startswith('/patches/'):
                parts = self.path.strip('/').split('/')
                if len(parts) == 3 and parts[2] in ('code.bin', 'exheader.bin') and '..' not in parts[1]:
                    fp = patch_dir / parts[1] / parts[2]
                    if fp.is_file():
                        sz = fp.stat().st_size
                        self.send_response(200)
                        self.send_header('Content-Type', 'application/octet-stream')
                        self.send_header('Content-Length', str(sz))
                        self.end_headers()
                        with fp.open('rb') as f:
                            while True:
                                chunk = f.read(65536)
                                if not chunk:
                                    break
                                self.wfile.write(chunk)
                        return
            self.send_error(404)

    manifest = build_manifest(patch_dir, base_url, args.version, args.build, args.notes)
    print(f'OTA Patch Server listening on {base_url}/updates.json')
    print(f'Put in sdmc:/3ds/port_updater.txt -> {base_url}/updates.json')
    print(f'Available patches ({len(manifest["ports"])}): {", ".join(sorted(manifest["ports"])) or "(none yet)"}')
    for gid, e in sorted(manifest['ports'].items()):
        print(f'  {gid}: v{e["version"]} (build {e["build"]}) code={e["code_size"]>>10} KB exh={e["exh_size"]>>10} KB')

    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer((args.host, args.port), Handler) as httpd:
        httpd.serve_forever()


if __name__ == '__main__':
    main()
