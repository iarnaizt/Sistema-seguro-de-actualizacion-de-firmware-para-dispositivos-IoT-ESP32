#!/usr/bin/env python3
"""DNS OTA de referencia (UDP, IPv4). Requiere dnslib.
Uso: python servidor_dns_ota_referencia.py --ip 192.168.1.44 --upstream 80.58.61.250
"""
import argparse
import ipaddress
import socketserver
from dnslib import DNSRecord, RR, A, PTR, QTYPE, RCODE

class Handler(socketserver.BaseRequestHandler):
    def handle(self):
        request, sock = self.request
        try:
            q = DNSRecord.parse(request)
            name = str(q.q.qname).lower()
            typ = QTYPE[q.q.qtype]
            cfg = self.server.cfg
            if name == cfg['domain'] or name == cfg['reverse']:
                response = q.reply()
                if name == cfg['domain'] and typ == 'A':
                    response.add_answer(RR(q.q.qname, QTYPE.A, rdata=A(cfg['ip']), ttl=60))
                elif name == cfg['reverse'] and typ == 'PTR':
                    response.add_answer(RR(q.q.qname, QTYPE.PTR, rdata=PTR(cfg['domain']), ttl=60))
                sock.sendto(response.pack(), self.client_address)
                print(f'{self.client_address[0]}: {name} ({typ})', flush=True)
            else:
                try:
                    sock.sendto(q.send(cfg['upstream'], port=53, timeout=3), self.client_address)
                except Exception as exc:
                    response = q.reply()
                    response.header.rcode = RCODE.SERVFAIL
                    sock.sendto(response.pack(), self.client_address)
                    print(f'ERROR consulta externa {name}: {exc}', flush=True)
        except Exception as exc:
            print(f'ERROR DNS: {exc}', flush=True)

class Server(socketserver.ThreadingUDPServer):
    allow_reuse_address = True
    daemon_threads = True

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--ip', default='192.168.1.44')
    p.add_argument('--domain', default='ota.home.arpa')
    p.add_argument('--upstream', default='80.58.61.250')
    p.add_argument('--host', default='0.0.0.0')
    a = p.parse_args()
    ipv4 = ipaddress.IPv4Address(a.ip)
    cfg = dict(ip=str(ipv4), domain=a.domain.rstrip('.').lower()+'.',
               reverse=ipv4.reverse_pointer+'.', upstream=a.upstream)
    with Server((a.host, 53), Handler) as server:
        server.cfg = cfg
        print(f'DNS escuchando en {a.host}:53; {cfg["domain"]} -> {cfg["ip"]}', flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
