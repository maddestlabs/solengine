import os, http.server, socketserver

web_dir = r'C:\git\solengine\build-webgl'
if os.path.exists(web_dir):
    os.chdir(web_dir)

class WebGLHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        '.wasm': 'application/wasm',
        '.js': 'application/javascript',
        '.mjs': 'application/javascript',
        '.json': 'application/json',
        '.svg': 'image/svg+xml',
        '.data': 'application/octet-stream',
    }

socketserver.TCPServer.allow_reuse_address = True
with socketserver.ThreadingTCPServer(('', 8081), WebGLHandler) as httpd:
    print('Serving WebGL2 HTTP on 0.0.0.0 port 8081...', flush=True)
    while True:
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            break
        except Exception:
            pass
