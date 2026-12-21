import os, http.server, socketserver

web_dir = r'C:\git\solengine\build-sollite'
if os.path.exists(web_dir):
    os.chdir(web_dir)

class SolLiteHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        '.wasm': 'application/wasm',
        '.js':   'application/javascript; charset=utf-8',
        '.mjs':  'application/javascript; charset=utf-8',
        '.css':  'text/css; charset=utf-8',
        '.json': 'application/json; charset=utf-8',
        '.eats': 'text/plain; charset=utf-8',
    }
    def end_headers(self):
        self.send_header('Cache-Control', 'no-cache')
        super().end_headers()

socketserver.TCPServer.allow_reuse_address = True
with socketserver.TCPServer(('', 8082), SolLiteHandler) as httpd:
    print('Serving SolLite on http://localhost:8082/index.html ...', flush=True)
    while True:
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            break
        except Exception:
            pass
