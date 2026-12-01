#!/usr/bin/env python3
"""Herramientas de firma de manifiestos OTA para Nano ESP32 (Python >=3.10).

Firma ECDSA P-256 + SHA-256 sobre los bytes exactos de firmware.json.
El binario queda vinculado al manifiesto mediante tamaño y SHA-256.
No genera claves TLS ni interactúa con el Nano.
"""

import argparse
import base64
import getpass
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec

SCHEMA = "nano-esp32-ota-manifest-v1"
MAX_MANIFEST = 4096


def json_bytes(obj):
    return (json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("utf-8")


def hash_archivo(ruta):
    h = hashlib.sha256()
    tamano = 0
    with ruta.open("rb") as f:
        for bloque in iter(lambda: f.read(1024 * 1024), b""):
            h.update(bloque)
            tamano += len(bloque)
    return tamano, h.hexdigest()


def guardar_exclusivo(ruta, contenido, modo=0o600):
    ruta.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(str(ruta), os.O_WRONLY | os.O_CREAT | os.O_EXCL, modo)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(contenido)
    except BaseException:
        ruta.unlink(missing_ok=True)
        raise


def escribir_atomico(ruta, contenido):
    ruta.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=ruta.parent, prefix=".temp_ota_", delete=False) as f:
        temporal = Path(f.name)
        f.write(contenido)
    try:
        os.replace(temporal, ruta)
    finally:
        temporal.unlink(missing_ok=True)


def copiar_atomico(origen, destino):
    destino.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=destino.parent, prefix=".temp_firmware_", delete=False) as f:
        temporal = Path(f.name)
    try:
        shutil.copyfile(origen, temporal)
        os.replace(temporal, destino)
    finally:
        temporal.unlink(missing_ok=True)


def nueva_clave(args):
    carpeta = Path(args.directorio).expanduser().resolve()
    privada = carpeta / "firma_privada.pem"
    publica = carpeta / "firma_publica.pem"
    if privada.exists() or publica.exists():
        raise ValueError("Ya existe alguna clave en el directorio; no se sobrescriben claves.")
    p1 = getpass.getpass("Contraseña NUEVA para cifrar la clave privada: ")
    p2 = getpass.getpass("Repetir contraseña: ")
    if not p1 or p1 != p2:
        raise ValueError("La contraseña no puede estar vacía y debe coincidir.")
    clave = ec.generate_private_key(ec.SECP256R1())
    pem_privada = clave.private_bytes(
        serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
        serialization.BestAvailableEncryption(p1.encode("utf-8"))
    )
    pem_publica = clave.public_key().public_bytes(
        serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo
    )
    guardar_exclusivo(privada, pem_privada)
    guardar_exclusivo(publica, pem_publica, modo=0o644)
    print(f"Clave privada cifrada: {privada}")
    print(f"Clave pública: {publica}")
    print("IMPORTANTE: NO publicar firma_privada.pem; hacer copia de seguridad protegida.")


def cargar_publica(ruta):
    clave = serialization.load_pem_public_key(ruta.read_bytes())
    if not isinstance(clave, ec.EllipticCurvePublicKey) or not isinstance(clave.curve, ec.SECP256R1):
        raise ValueError("La clave pública debe ser ECDSA P-256.")
    return clave


def validar_manifiesto(datos):
    if len(datos) > MAX_MANIFEST:
        raise ValueError("Manifiesto demasiado grande.")
    m = json.loads(datos.decode("utf-8"))
    if not isinstance(m, dict) or set(m) != {"schema", "version", "size", "sha256"}:
        raise ValueError("Campos de manifiesto no válidos.")
    if m["schema"] != SCHEMA:
        raise ValueError("Esquema de manifiesto desconocido.")
    if not isinstance(m["version"], str) or not m["version"] or len(m["version"]) > 32:
        raise ValueError("Versión inválida.")
    if not isinstance(m["size"], int) or isinstance(m["size"], bool) or m["size"] <= 0:
        raise ValueError("Tamaño inválido.")
    if not isinstance(m["sha256"], str) or len(m["sha256"]) != 64 or any(c not in '0123456789abcdef' for c in m["sha256"]):
        raise ValueError("SHA-256 inválido.")
    return m


def firmar(args):
    firmware = Path(args.firmware).expanduser().resolve()
    privada = Path(args.clave).expanduser().resolve()
    salida = Path(args.salida).expanduser().resolve()
    if not firmware.is_file():
        raise ValueError("No se encuentra el firmware.bin de origen.")
    if salida == firmware.parent or (salida / "firmware.bin") == firmware:
        raise ValueError("Usar una carpeta de salida separada del binario de origen.")
    if not args.version or len(args.version) > 32 or any(c not in '0123456789.' for c in args.version):
        raise ValueError("La versión debe tener hasta 32 caracteres numéricos o puntos (p. ej. 1.0.2).")
    secreto = getpass.getpass("Contraseña de la clave privada de firma: ")
    clave = serialization.load_pem_private_key(privada.read_bytes(), password=secreto.encode("utf-8"))
    if not isinstance(clave, ec.EllipticCurvePrivateKey) or not isinstance(clave.curve, ec.SECP256R1):
        raise ValueError("La clave privada debe ser ECDSA P-256.")
    size, sha = hash_archivo(firmware)
    if not size:
        raise ValueError("El binario está vacío.")
    manifiesto = json_bytes({"schema": SCHEMA, "version": args.version, "size": size, "sha256": sha})
    firma = clave.sign(manifiesto, ec.ECDSA(hashes.SHA256()))  # DER ASN.1, no base64
    validar_manifiesto(manifiesto)
    salida.mkdir(parents=True, exist_ok=True)
    copiar_atomico(firmware, salida / "firmware.bin")
    size_copia, sha_copia = hash_archivo(salida / "firmware.bin")
    if (size_copia, sha_copia) != (size, sha):
        raise ValueError("El firmware copiado no coincide con el firmado. NO publicar.")
    escribir_atomico(salida / "firmware.sig", firma)
    escribir_atomico(salida / "firmware.json", manifiesto)  # publicación del manifiesto al final
    print(f"Archivos listos en: {salida}")
    print(f"Versión: {args.version} | Tamaño: {size} bytes | SHA-256: {sha}")
    print("Firma: ECDSA P-256 + SHA-256; formato firma.sig: ASN.1 DER binario.")
    print("ATENCIÓN: copiar los tres archivos al servidor como un conjunto coherente.")


def verificar(args):
    carpeta = Path(args.directorio).expanduser().resolve()
    publica = cargar_publica(Path(args.publica).expanduser().resolve())
    manifiesto = (carpeta / "firmware.json").read_bytes()
    firma = (carpeta / "firmware.sig").read_bytes()
    if not firma or len(firma) > 256:
        raise ValueError("Tamaño de firma inválido.")
    try:
        publica.verify(firma, manifiesto, ec.ECDSA(hashes.SHA256()))
    except InvalidSignature:
        raise ValueError("FIRMA INVALIDA: el manifiesto no está autorizado.") from None
    meta = validar_manifiesto(manifiesto)
    size, sha = hash_archivo(carpeta / "firmware.bin")
    if size != meta["size"] or sha != meta["sha256"]:
        raise ValueError("FIRMWARE INVALIDO: tamaño o SHA-256 no coincide con el manifiesto firmado.")
    print("VERIFICACIÓN CORRECTA: firma, tamaño y SHA-256 válidos.")
    print(f"Versión: {meta['version']} | SHA-256: {sha}")


def main():
    p = argparse.ArgumentParser(description="Firma ECDSA P-256 para manifiestos OTA Nano ESP32")
    s = p.add_subparsers(dest="accion", required=True)
    a = s.add_parser("crear-claves", help="Generar pareja ECDSA independiente de la CA TLS")
    a.add_argument("--directorio", required=True, help="Carpeta PRIVADA para guardar las claves")
    a.set_defaults(fn=nueva_clave)
    a = s.add_parser("firmar", help="Preparar binario, manifiesto firmado y firma")
    a.add_argument("--firmware", required=True, help="Ruta al firmware.bin compilado")
    a.add_argument("--version", required=True, help="Versión numérica, p.ej. 1.0.2")
    a.add_argument("--clave", required=True, help="Ruta a firma_privada.pem cifrada")
    a.add_argument("--salida", required=True, help="Carpeta de publicación provisional (SIN claves privadas)")
    a.set_defaults(fn=firmar)
    a = s.add_parser("verificar", help="Verificar firma y binario antes de publicar")
    a.add_argument("--directorio", required=True, help="Carpeta con firmware.json, firmware.sig y firmware.bin")
    a.add_argument("--publica", required=True, help="Ruta a firma_publica.pem")
    a.set_defaults(fn=verificar)
    args = p.parse_args()
    try:
        args.fn(args)
    except (OSError, ValueError, TypeError, json.JSONDecodeError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
