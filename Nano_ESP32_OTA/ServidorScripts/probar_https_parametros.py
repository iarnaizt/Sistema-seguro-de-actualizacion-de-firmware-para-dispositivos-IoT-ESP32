#!/usr/bin/env python3
"""Comprueba HTTPS, la CA privada y HTTP Basic del servidor OTA.

Compatible con Python 3.11+ en Windows y Linux. No requiere paquetes externos.
"""

import argparse
import base64
import getpass
import ipaddress
import ssl
import sys
import urllib.error
import urllib.request
from pathlib import Path


def leer_argumentos():
    parser = argparse.ArgumentParser(
        description="Prueba la conexion HTTPS del servidor OTA con una CA privada."
    )
    parser.add_argument(
        "--ip", required=True, help="IP del servidor HTTPS (por ejemplo, 192.168.1.44)"
    )
    parser.add_argument(
        "--ca", required=True, type=Path, help="Ruta del certificado de la CA (ca.crt)"
    )
    parser.add_argument(
        "--puerto", type=int, default=8443, help="Puerto HTTPS (predeterminado: 8443)"
    )
    parser.add_argument(
        "--ruta", default="/firmware/version.txt",
        help="Ruta HTTP del fichero (predeterminado: /firmware/version.txt)"
    )
    parser.add_argument(
        "--usuario", help="Usuario HTTP Basic (si se omite, se solicita por teclado)"
    )
    args = parser.parse_args()

    try:
        args.ip = str(ipaddress.IPv4Address(args.ip))
    except ipaddress.AddressValueError:
        parser.error("--ip debe ser una direccion IPv4 valida")

    if not 1 <= args.puerto <= 65535:
        parser.error("--puerto debe estar entre 1 y 65535")

    if not args.ruta.startswith("/") or args.ruta.startswith("//"):
        parser.error("--ruta debe comenzar por una sola barra '/', por ejemplo /firmware/version.txt")

    args.ca = args.ca.expanduser().resolve()
    if not args.ca.is_file():
        parser.error(f"No se encuentra el certificado CA: {args.ca}")

    return args


def main():
    args = leer_argumentos()
    url = f"https://{args.ip}:{args.puerto}{args.ruta}"

    try:
        contexto = ssl.create_default_context(cafile=str(args.ca))
        contexto.verify_mode = ssl.CERT_REQUIRED
        contexto.check_hostname = True
        contexto.minimum_version = ssl.TLSVersion.TLSv1_2
    except (OSError, ssl.SSLError) as error:
        print(f"ERROR cargando la CA: {error}", file=sys.stderr)
        return 1

    usuario = args.usuario if args.usuario is not None else input("Usuario OTA: ")
    clave = getpass.getpass("Password OTA: ")

    token = base64.b64encode(f"{usuario}:{clave}".encode("utf-8")).decode("ascii")
    peticion = urllib.request.Request(url)
    peticion.add_header("Authorization", f"Basic {token}")

    # Evitar que un proxy configurado en el sistema desvie una prueba LAN.
    apertura = urllib.request.build_opener(
        urllib.request.ProxyHandler({}),
        urllib.request.HTTPSHandler(context=contexto),
    )

    print("\nConectando al servidor HTTPS...")
    print("URL:", url)
    print("CA:", args.ca)

    try:
        with apertura.open(peticion, timeout=10) as respuesta:
            contenido = respuesta.read().decode("utf-8", errors="replace")
            print("\nCertificado TLS verificado correctamente")
            print("Autenticacion HTTP Basic aceptada")
            print("Codigo HTTP:", respuesta.status)
            print(f"\nContenido de {args.ruta}:")
            print(contenido.strip())
            return 0

    except urllib.error.HTTPError as error:
        print(f"ERROR HTTP {error.code}")
        if error.code == 401:
            print("Usuario o password ausentes o incorrectos")
        elif error.code == 403:
            print("Acceso prohibido")
        elif error.code == 404:
            print("El fichero solicitado no existe")
        return 1

    except urllib.error.URLError as error:
        motivo = error.reason
        if isinstance(motivo, ssl.SSLCertVerificationError):
            print("ERROR: El certificado TLS no es valido para esta CA o IP")
        else:
            print("ERROR de conexion HTTPS")
        print(motivo)
        return 1

    except (ssl.SSLError, OSError) as error:
        print("ERROR de conexion HTTPS/TLS")
        print(error)
        return 1


if __name__ == "__main__":
    sys.exit(main())
