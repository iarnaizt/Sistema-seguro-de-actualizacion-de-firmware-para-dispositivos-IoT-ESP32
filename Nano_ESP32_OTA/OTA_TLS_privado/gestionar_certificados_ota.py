#!/usr/bin/env python3
"""Genera o renueva certificados TLS privados para Nano ESP32 OTA.

Funciona en Windows y Linux. Requiere: pip install cryptography

Ejemplos:
  python gestionar_certificados_ota.py crear --dns ota.home.arpa --ip 192.168.1.41
  python gestionar_certificados_ota.py renovar --dns ota.home.arpa --ip 192.168.1.41
  python gestionar_certificados_ota.py renovar --directorio /ruta/certs --dns ota.home.arpa --ip 192.168.1.41

'crear' crea CA y certificado de servidor desde cero, sin sobreescribir archivos.
'renovar' reutiliza la CA existente y coloca un nuevo certificado de servidor
          en una subcarpeta independiente sin tocar los archivos en uso.
"""

import argparse
import ipaddress
import os
import re
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding, rsa
from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID


def crear_clave():
    return rsa.generate_private_key(public_exponent=65537, key_size=2048)


def serializar_clave(clave):
    return clave.private_bytes(
        encoding=serialization.Encoding.PEM,
        format=serialization.PrivateFormat.TraditionalOpenSSL,
        encryption_algorithm=serialization.NoEncryption(),
    )


def guardar_sin_sobrescribir(ruta, contenido, es_clave=False):
    """Crear un archivo nuevo exclusivamente (nunca sobrescribir)."""
    descriptor = os.open(str(ruta), os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600 if es_clave else 0o644)
    try:
        with os.fdopen(descriptor, "wb") as archivo:
            archivo.write(contenido)
    except BaseException:
        ruta.unlink(missing_ok=True)
        raise


def verificar_firma_ca(certificado, certificado_ca):
    certificado_ca.public_key().verify(
        certificado.signature,
        certificado.tbs_certificate_bytes,
        padding.PKCS1v15(),
        certificado.signature_hash_algorithm,
    )


def nueva_ca(ahora):
    clave = crear_clave()
    sujeto = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "NanoESP32 OTA Root CA")])
    cert = (
        x509.CertificateBuilder()
        .subject_name(sujeto)
        .issuer_name(sujeto)
        .public_key(clave.public_key())
        .serial_number(x509.random_serial_number())
        .not_valid_before(ahora - timedelta(days=1))
        .not_valid_after(ahora + timedelta(days=3650))
        .add_extension(x509.BasicConstraints(ca=True, path_length=0), critical=True)
        .add_extension(x509.SubjectKeyIdentifier.from_public_key(clave.public_key()), critical=False)
        .add_extension(x509.AuthorityKeyIdentifier.from_issuer_public_key(clave.public_key()), critical=False)
        .add_extension(
            x509.KeyUsage(
                digital_signature=False, content_commitment=False, key_encipherment=False,
                data_encipherment=False, key_agreement=False, key_cert_sign=True,
                crl_sign=True, encipher_only=False, decipher_only=False,
            ),
            critical=True,
        )
        .sign(clave, hashes.SHA256())
    )
    verificar_firma_ca(cert, cert)
    return clave, cert


def cargar_ca(directorio, ahora):
    ruta_cert = directorio / "ca.crt"
    ruta_clave = directorio / "ca.key"
    if not ruta_cert.is_file() or not ruta_clave.is_file():
        raise ValueError("Para renovar deben existir ca.crt y ca.key en --directorio.")
    cert = x509.load_pem_x509_certificate(ruta_cert.read_bytes())
    clave = serialization.load_pem_private_key(ruta_clave.read_bytes(), password=None)
    if not isinstance(clave, rsa.RSAPrivateKey) or not isinstance(cert.public_key(), rsa.RSAPublicKey):
        raise ValueError("Este script solo admite CA RSA.")
    if clave.public_key().public_bytes(serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo) != cert.public_key().public_bytes(serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo):
        raise ValueError("ca.key no corresponde al certificado ca.crt.")
    if cert.subject != cert.issuer:
        raise ValueError("Se espera una CA raiz autofirmada.")
    try:
        if not cert.extensions.get_extension_for_class(x509.BasicConstraints).value.ca:
            raise ValueError("ca.crt no tiene BasicConstraints CA:TRUE.")
    except x509.ExtensionNotFound as exc:
        raise ValueError("ca.crt no tiene extension BasicConstraints.") from exc
    try:
        uso = cert.extensions.get_extension_for_class(x509.KeyUsage).value
        if not uso.key_cert_sign:
            raise ValueError("La CA no tiene permiso para firmar certificados.")
    except x509.ExtensionNotFound:
        # Compatibilidad con la CA original creada por el script Windows.
        pass
    verificar_firma_ca(cert, cert)
    if not (cert.not_valid_before_utc <= ahora < cert.not_valid_after_utc):
        raise ValueError("La CA no esta vigente.")
    return clave, cert


def nuevo_servidor(clave_ca, cert_ca, dns, ip, ahora):
    inicio = ahora - timedelta(days=1)
    fin = min(ahora + timedelta(days=365), cert_ca.not_valid_after_utc)
    if inicio >= fin:
        raise ValueError("Vigencia insuficiente de la CA.")
    clave = crear_clave()
    cert = (
        x509.CertificateBuilder()
        .subject_name(x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, dns)]))
        .issuer_name(cert_ca.subject)
        .public_key(clave.public_key())
        .serial_number(x509.random_serial_number())
        .not_valid_before(inicio)
        .not_valid_after(fin)
        .add_extension(x509.BasicConstraints(ca=False, path_length=None), critical=True)
        .add_extension(
            x509.KeyUsage(
                digital_signature=True, content_commitment=False, key_encipherment=True,
                data_encipherment=False, key_agreement=False, key_cert_sign=False,
                crl_sign=False, encipher_only=False, decipher_only=False,
            ),
            critical=True,
        )
        .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
        .add_extension(x509.SubjectAlternativeName([x509.DNSName(dns), x509.IPAddress(ip)]), critical=False)
        .add_extension(x509.SubjectKeyIdentifier.from_public_key(clave.public_key()), critical=False)
        .add_extension(x509.AuthorityKeyIdentifier.from_issuer_public_key(cert_ca.public_key()), critical=False)
        .sign(clave_ca, hashes.SHA256())
    )
    verificar_firma_ca(cert, cert_ca)
    return clave, cert


def validar_dns(nombre):
    nombre = nombre.rstrip(".").lower()
    if len(nombre) > 253 or not nombre or not all(
        0 < len(parte) <= 63 and re.fullmatch(r"[a-z0-9](?:[a-z0-9-]*[a-z0-9])?", parte)
        for parte in nombre.split(".")
    ):
        raise ValueError("Nombre DNS invalido: " + nombre)
    return nombre


def main():
    parser = argparse.ArgumentParser(description="Crear o renovar certificados OTA TLS en Windows y Linux.")
    parser.add_argument("accion", choices=["crear", "renovar"], help="crear CA y servidor; renovar solo servidor")
    parser.add_argument("--dns", default="ota.home.arpa", help="nombre DNS del servidor (predeterminado: ota.home.arpa)")
    parser.add_argument("--ip", required=True, help="IP del servidor (por ejemplo 192.168.1.41)")
    parser.add_argument("--directorio", type=Path, default=Path(__file__).resolve().parent, help="carpeta que contiene ca.crt y ca.key (o destino de crear)")
    args = parser.parse_args()
    dns = validar_dns(args.dns)
    ip = ipaddress.ip_address(args.ip)
    base = args.directorio.expanduser().resolve()
    ahora = datetime.now(timezone.utc)

    if args.accion == "crear":
        base.mkdir(parents=True, exist_ok=True)
        archivos = [base / nombre for nombre in ("ca.crt", "ca.key", "servidor.crt", "servidor.key")]
        if any(ruta.exists() for ruta in archivos):
            raise FileExistsError("Ya existen certificados en la carpeta; 'crear' NO puede sobrescribirlos. Para conservar la CA utiliza 'renovar'.")
        clave_ca, cert_ca = nueva_ca(ahora)
        clave_servidor, cert_servidor = nuevo_servidor(clave_ca, cert_ca, dns, ip, ahora)
        guardar_sin_sobrescribir(base / "ca.key", serializar_clave(clave_ca), es_clave=True)
        guardar_sin_sobrescribir(base / "ca.crt", cert_ca.public_bytes(serialization.Encoding.PEM))
        guardar_sin_sobrescribir(base / "servidor.key", serializar_clave(clave_servidor), es_clave=True)
        guardar_sin_sobrescribir(base / "servidor.crt", cert_servidor.public_bytes(serialization.Encoding.PEM))
        destino = base
        print("CA y certificado de servidor creados desde cero.")
    else:
        clave_ca, cert_ca = cargar_ca(base, ahora)
        clave_servidor, cert_servidor = nuevo_servidor(clave_ca, cert_ca, dns, ip, ahora)
        carpeta_renovaciones = base / "certificados_renovados"
        carpeta_renovaciones.mkdir(exist_ok=True)
        sufijo = ahora.strftime("%Y%m%d_%H%M%S_%f_UTC")
        destino = carpeta_renovaciones / sufijo
        destino.mkdir(exist_ok=False)
        guardar_sin_sobrescribir(destino / "servidor.key", serializar_clave(clave_servidor), es_clave=True)
        guardar_sin_sobrescribir(destino / "servidor.crt", cert_servidor.public_bytes(serialization.Encoding.PEM))
        print("Certificado de servidor renovado usando la CA existente.")
        print("ca.crt y ca.key NO se han modificado.")

    print(f"Nombre DNS: {dns}")
    print(f"IP: {ip}")
    print(f"Vigencia del certificado: {cert_servidor.not_valid_before_utc.isoformat()} a {cert_servidor.not_valid_after_utc.isoformat()}")
    print(f"Archivos guardados en: {destino}")
    print("IMPORTANTE: guarda ca.key fuera del servidor publico y no la compartas.")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        sys.exit(1)
