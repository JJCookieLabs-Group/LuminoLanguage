"""Loopback-only test fixture for api_client.lmno, not a production API."""
from http.server import BaseHTTPRequestHandler, HTTPServer
import json

class Handler(BaseHTTPRequestHandler):
    messages = []
    def respond(self, status, value):
        data = json.dumps(value, ensure_ascii=False).encode('utf-8')
        self.send_response(status)
        self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def do_GET(self):
        if self.path != '/api/msg': return self.respond(404, {'error':'Not found'})
        self.respond(200, self.messages)
    def do_POST(self):
        if self.path != '/api/msg': return self.respond(404, {'error':'Not found'})
        try:
            size = int(self.headers.get('Content-Length', '0'))
            if not 0 < size <= 8192: return self.respond(400, {'error':'Invalid size'})
            self.connection.settimeout(3)
            item = json.loads(self.rfile.read(size))
            if not isinstance(item, dict) or not isinstance(item.get('message'), str):
                return self.respond(400, {'error':'Expected message string'})
        except (ValueError, OSError): return self.respond(400, {'error':'Invalid JSON'})
        if len(self.messages) >= 100: self.messages.pop(0)
        self.messages.append({'message':item['message']})
        self.respond(201, {'success': True})

if __name__ == '__main__':
    with HTTPServer(('127.0.0.1',8765),Handler) as server:
        print('Test API: http://127.0.0.1:8765/api/msg',flush=True)
        try: server.serve_forever()
        except KeyboardInterrupt: pass
