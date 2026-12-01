#!/usr/bin/env python3
"""Servidor HTTPS OTA de referencia. Python 3.10+, solo biblioteca estándar.
Ejecutar con OTA_USUARIO y OTA_CLAVE definidos en entorno. No exponer a Internet.
"""
import argparse
import base64
import hmac
import os
import ssl
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

class OTAHandler(SimpleHTTPRequestHandler):
    def _autorizado(self):
        esperado = (os.environ['OTA_USUARIO'] + ':' + os.environ['OTA_CLAVE']).encode('utf-8')
        encabezado = self.headers.get('Authorization', '')
        if not encabezado.startswith('Basic '):
            return False
        try:
            recibido = base64.b64decode(encabezado[6:].strip(), validate=True)
        except (ValueError, Exception):
            return False
        return hmac.compare_digest(recibido, esperado)

    def _verificar(self):
        if not self._autorizado():
            self.send_response(401)
            self.send_header('WWW-Authenticate', 'Basic realm="OTA"')
            self.send_header('Content-Length', '0')
            self.end_headers()
            return False
        return True

    def do_GET(self):
        if self._verificar():
            super().do_GET()

    def do_HEAD(self):
        if self._verificar():
            super().do_HEAD()

    def log_message(self, formato, *args):
        super().log_message(formato, *args)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--root', type=Path, default=Path('servidor'))
    parser.add_argument('--cert', type=Path, required=True)
    parser.add_argument('--key', type=Path, required=True)
    parser.add_argument('--host', default='0.0.0.0')
    parser.add_argument('--port', type=int, default=8443)
    args = parser.parse_args()
    if not os.environ.get('OTA_USUARIO') or not os.environ.get('OTA_CLAVE'):
        raise SystemExit('Faltan OTA_USUARIO u OTA_CLAVE en las variables de entorno')
    root = args.root.resolve(strict=True)
    handler = partial(OTAHandler, directory=str(root))
    server = ThreadingHTTPServer((args.host, args.port), handler)
    server.daemon_threads = True
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_2
    ctx.load_cert_chain(certfile=str(args.cert), keyfile=str(args.key))
    server.socket = ctx.wrap_socket(server.socket, server_side=True)
    print(f'HTTPS OTA escuchando en {args.host}:{args.port}; raiz: {root}', flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()

if __name__ == '__main__':
    main()
