#!/usr/bin/env python3
"""Immutable, local content-addressed exact-byte gzip evidence.

Objects are keyed by raw SHA-256 and atomically published without replacement.
Receipts contain relative object references, raw/archive hashes and provenance;
they never assert a test or campaign passed. Call verify_receipt before use.
The default store is ignored local ReviewArtifacts/EvidenceObjects/sha256.
"""
from __future__ import annotations

import argparse
import datetime as dt
import gzip
import hashlib
import io
import json
import os
from pathlib import Path, PureWindowsPath
import re
import stat
import sys
import uuid
import zlib
from typing import Any, Iterable

SCHEMA = 1
KIND = "review_evidence_store_receipt"
OBJECT_FORMAT = {"codec": "gzip", "compression_level": 1, "mtime": 0}
DEFAULT_STORE = "ReviewArtifacts/EvidenceObjects/sha256"
_HASH = re.compile(r"[0-9a-f]{64}\Z")
_CHUNK = 1024 * 1024


class EvidenceStoreError(ValueError):
    """Unsafe path, changed input, corrupt object, or immutable-name conflict."""


def _need(condition: bool, message: str) -> None:
    if not condition:
        raise EvidenceStoreError(message)


def _absolute(path: os.PathLike[str] | str, base: Path | None = None) -> Path:
    value = Path(path)
    if not value.is_absolute():
        value = (base or Path.cwd()) / value
    # Normalize lexically; resolve() would silently follow forbidden links.
    return Path(os.path.abspath(os.fspath(value)))


def _is_link(info: os.stat_result) -> bool:
    return stat.S_ISLNK(info.st_mode) or bool(
        getattr(info, "st_file_attributes", 0) & 0x400  # Windows reparse point
    )


def _no_links(path: Path, *, missing_ok: bool = False) -> None:
    for part in [*reversed(path.parents), path]:
        try:
            info = os.lstat(part)
        except FileNotFoundError:
            if missing_ok:
                return
            raise EvidenceStoreError(f"Required path is missing: {part}") from None
        _need(not _is_link(info), f"Symlink/reparse paths are forbidden: {part}")
        if part != path:
            _need(stat.S_ISDIR(info.st_mode), f"Parent is not a directory: {part}")


def _root(root: os.PathLike[str] | str | None) -> Path | None:
    if root is None:
        return None
    result = _absolute(root)
    _no_links(result)
    _need(result.is_dir(), f"Root is not a directory: {result}")
    return result


def _scoped(path: os.PathLike[str] | str, root: Path | None) -> Path:
    result = _absolute(path, root)
    _need(root is None or result.is_relative_to(root), f"Path escapes root: {result}")
    _no_links(result, missing_ok=True)
    return result


def _mkdirs(directory: Path) -> None:
    for part in [*reversed(directory.parents), directory]:
        try:
            info = os.lstat(part)
        except FileNotFoundError:
            try:
                os.mkdir(part, 0o700)
            except FileExistsError:
                pass
            info = os.lstat(part)
        _need(not _is_link(info) and stat.S_ISDIR(info.st_mode),
              f"Unsafe directory: {part}")
    _no_links(directory)


def _identity(info: os.stat_result) -> tuple[int, int]:
    return info.st_dev, info.st_ino


def _descriptor_parent(fd: int) -> Path | None:
    """Check the actual opened location as well as pathname link metadata."""
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes
        import msvcrt

        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        final_name = kernel.GetFinalPathNameByHandleW
        final_name.argtypes = [wintypes.HANDLE, wintypes.LPWSTR, wintypes.DWORD,
                              wintypes.DWORD]
        final_name.restype = wintypes.DWORD
        buffer = ctypes.create_unicode_buffer(32768)
        length = final_name(msvcrt.get_osfhandle(fd), buffer, len(buffer), 0)
        _need(0 < length < len(buffer), "Cannot verify opened file location")
        value = buffer.value
        if value.startswith("\\\\?\\UNC\\"):
            value = "\\\\" + value[8:]
        elif value.startswith("\\\\?\\"):
            value = value[4:]
        return _absolute(value).parent
    proc = Path(f"/proc/self/fd/{fd}")
    if proc.exists():
        return _absolute(os.readlink(proc)).parent
    return None


def _check_descriptor(fd: int, path: Path) -> None:
    _need(stat.S_ISREG(os.fstat(fd).st_mode), f"Not a regular file: {path}")
    parent = _descriptor_parent(fd)
    _need(parent is None or parent == path.parent,
          f"Opened file parent escaped the requested path: {path}")


def _read_checked(path: Path) -> bytes:
    _no_links(path)
    initial = os.lstat(path)
    _need(stat.S_ISREG(initial.st_mode), f"Not a regular file: {path}")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(path, flags)
    try:
        _check_descriptor(fd, path)
        opened = os.fstat(fd)
        _need(_identity(initial) == _identity(opened), f"Input replaced while opening: {path}")
        chunks = []
        while True:
            block = os.read(fd, _CHUNK)
            if not block:
                break
            chunks.append(block)
        final = os.fstat(fd)
        _no_links(path)
        current = os.lstat(path)
        _need(_identity(opened) == _identity(current)
              and (opened.st_size, opened.st_mtime_ns) == (final.st_size, final.st_mtime_ns)
              and (final.st_size, final.st_mtime_ns) == (current.st_size, current.st_mtime_ns),
              f"Input changed during exact-byte read: {path}")
        result = b"".join(chunks)
        _need(len(result) == final.st_size, f"Input size changed during read: {path}")
        return result
    finally:
        os.close(fd)


def _sha(raw: bytes) -> str:
    return hashlib.sha256(raw).hexdigest()


def _compress(raw: bytes) -> bytes:
    buffer = io.BytesIO()
    with gzip.GzipFile(filename="", mode="wb", compresslevel=1, mtime=0,
                       fileobj=buffer) as stream:
        stream.write(raw)
    return buffer.getvalue()


def _object_name(raw_sha256: str) -> str:
    _need(isinstance(raw_sha256, str) and bool(_HASH.fullmatch(raw_sha256)),
          "Invalid lowercase raw SHA-256")
    return f"{raw_sha256[:2]}/{raw_sha256[2:4]}/{raw_sha256}.gz"


def _exists(path: Path) -> bool:
    try:
        os.lstat(path)
        return True
    except FileNotFoundError:
        return False


def _publish(path: Path, raw: bytes) -> None:
    """Publish a complete file exclusively; never expose a partial cache object."""
    _mkdirs(path.parent)
    _no_links(path, missing_ok=True)
    if _exists(path):
        raise FileExistsError(f"Immutable evidence name already exists: {path}")
    temporary = path.parent / f".review-evidence-{uuid.uuid4().hex}.tmp"
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0)
    flags |= getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(temporary, flags, 0o600)
    created = os.fstat(fd)
    try:
        try:
            _check_descriptor(fd, temporary)
            view = memoryview(raw)
            while view:
                count = os.write(fd, view)
                _need(count > 0, "Exact evidence write made no progress")
                view = view[count:]
            os.fsync(fd)
        finally:
            os.close(fd)
        _no_links(temporary)
        _need(_identity(os.lstat(temporary)) == _identity(created),
              "Temporary evidence file was replaced")
        _no_links(path, missing_ok=True)
        # Same-directory hard-link publication is atomic and fails if destination exists.
        # Unlike rename(), this cannot replace a competing writer's immutable object.
        os.link(temporary, path, follow_symlinks=False)
        _no_links(path)
        _need(_identity(os.lstat(path)) == _identity(created),
              "Published evidence identity differs")
    finally:
        # Delete only this writer's exact, checked temporary file, never another path.
        _no_links(temporary)
        _need(_identity(os.lstat(temporary)) == _identity(created),
              "Temporary evidence cleanup identity differs")
        os.unlink(temporary)


def _object_bytes(path: Path, raw_sha256: str, raw_bytes: int,
                  archive_sha256: str | None = None,
                  archive_bytes: int | None = None,
                  expected_raw: bytes | None = None) -> tuple[bytes, bytes]:
    packed = _read_checked(path)
    if archive_sha256 is not None:
        _need(_sha(packed) == archive_sha256, f"Archive hash mismatch: {path}")
    if archive_bytes is not None:
        _need(len(packed) == archive_bytes, f"Archive size mismatch: {path}")
    _need(len(packed) >= 18 and packed[:10] == b"\x1f\x8b\x08\x00\x00\x00\x00\x00\x04\xff",
          f"Object is not the new deterministic gzip-level1 format: {path}")
    try:
        with gzip.GzipFile(fileobj=io.BytesIO(packed), mode="rb") as stream:
            raw = stream.read(raw_bytes + 1)
            _need(len(raw) == raw_bytes and stream.read(1) == b"",
                  f"Raw size mismatch: {path}")
    except (OSError, EOFError, zlib.error) as error:
        raise EvidenceStoreError(f"Corrupt gzip object: {path}") from error
    _need(_sha(raw) == raw_sha256, f"Raw hash mismatch: {path}")
    if expected_raw is not None:
        _need(raw == expected_raw, f"Content-address collision or changed object: {path}")
    return raw, packed


def _put(raw: bytes, store_root: Path) -> dict[str, Any]:
    digest = _sha(raw)
    relative = _object_name(digest)
    path = store_root / relative
    _no_links(path, missing_ok=True)
    hit = _exists(path)
    if not hit:
        packed = _compress(raw)
        # Verify compressor output before publication as well as its durable readback.
        _need(gzip.decompress(packed) == raw, "Compressor exact-byte roundtrip failed")
        try:
            _publish(path, packed)
        except FileExistsError:
            hit = True  # A concurrent writer won. Verify its entire object below.
    _, packed = _object_bytes(path, digest, len(raw), expected_raw=raw)
    return {"object": relative, "raw_sha256": digest, "raw_bytes": len(raw),
            "archive_sha256": _sha(packed), "archive_bytes": len(packed),
            "cache_hit": hit}


def read_object(entry: dict[str, Any], store_root: os.PathLike[str] | str,
                root: os.PathLike[str] | str | None = None) -> bytes:
    """Read and authenticate one receipt entry; never trust its object pathname."""
    boundary = _root(root)
    store = _scoped(store_root, boundary)
    _need(isinstance(entry, dict), "Invalid object reference")
    relative = _object_name(entry.get("raw_sha256"))
    _need(entry.get("object") == relative, "Object reference is not its canonical relative path")
    for key in ("raw_bytes", "archive_bytes"):
        _need(type(entry.get(key)) is int and entry[key] >= 0, f"Invalid {key}")
    _need(isinstance(entry.get("archive_sha256"), str)
          and bool(_HASH.fullmatch(entry["archive_sha256"])), "Invalid archive SHA-256")
    raw, _ = _object_bytes(store / relative, entry["raw_sha256"], entry["raw_bytes"],
                           entry["archive_sha256"], entry["archive_bytes"])
    return raw


def verify_receipt(receipt_path: os.PathLike[str] | str,
                   store_root: os.PathLike[str] | str,
                   root: os.PathLike[str] | str | None = None,
                   *, expected_sha256: str | None = None) -> dict[str, Any]:
    """Authenticate all referenced objects against the exact receipt pins before use."""
    boundary = _root(root)
    receipt = _scoped(receipt_path, boundary)
    store = _scoped(store_root, boundary)
    receipt_raw = _read_checked(receipt)
    if expected_sha256 is not None:
        _need(bool(_HASH.fullmatch(expected_sha256)) and _sha(receipt_raw) == expected_sha256,
              "Receipt differs from caller's trusted SHA-256 pin")
    try:
        result = _json(receipt_raw.decode("utf-8"))
    except (UnicodeError, json.JSONDecodeError) as error:
        raise EvidenceStoreError("Invalid evidence receipt JSON") from error
    _need(isinstance(result, dict) and type(result.get("schema")) is int
          and result.get("schema") == SCHEMA
          and result.get("kind") == KIND and result.get("object_format") == OBJECT_FORMAT,
          "Unsupported evidence receipt schema/format")
    declared = result.get("store_root")
    _need(isinstance(declared, str) and declared != ""
          and not Path(declared).is_absolute() and not PureWindowsPath(declared).is_absolute(),
          "Store reference must be relative")
    _need(_scoped(receipt.parent / declared, boundary) == store,
          "Receipt declares another store root")
    entries = result.get("entries")
    _need(isinstance(entries, list) and entries, "Receipt has no input evidence")
    verified = set()
    for entry in entries:
        _need(isinstance(entry, dict) and isinstance(entry.get("source"), str)
              and "provenance" in entry, "Evidence source/provenance missing")
        _object_name(entry.get("raw_sha256"))
        _need(entry.get("object") == _object_name(entry["raw_sha256"]),
              "Object reference is not its canonical relative path")
        _need(all(type(entry.get(key)) is int and entry[key] >= 0
                  for key in ("raw_bytes", "archive_bytes"))
              and isinstance(entry.get("archive_sha256"), str)
              and bool(_HASH.fullmatch(entry["archive_sha256"])),
              "Invalid object hash/size reference")
        # Every reference is structurally checked, even when its raw object is shared.
        key = (entry.get("object"), entry.get("raw_sha256"), entry.get("raw_bytes"),
               entry.get("archive_sha256"), entry.get("archive_bytes"))
        if key not in verified:
            read_object(entry, store, boundary)
            verified.add(key)
    _need(type(result.get("input_count")) is int and result["input_count"] == len(entries)
          and type(result.get("object_count")) is int
          and result["object_count"] == len({entry["raw_sha256"] for entry in entries}),
          "Receipt input/object census differs")
    return result


def _json(value: str) -> Any:
    def unique(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        result = {}
        for key, item in pairs:
            _need(key not in result, f"Duplicate JSON key: {key}")
            result[key] = item
        return result

    def finite(value: str) -> Any:
        raise EvidenceStoreError(f"Non-finite JSON constant: {value}")

    return json.loads(value, object_pairs_hook=unique, parse_constant=finite)


def preserve_inputs(paths: Iterable[os.PathLike[str] | str],
                    store_root: os.PathLike[str] | str,
                    receipt_path: os.PathLike[str] | str,
                    root: os.PathLike[str] | str | None = None,
                    provenance: Any = None) -> dict[str, Any]:
    """Preserve exact files once per raw hash and publish one exclusive run receipt.

    With root supplied, relative paths use that base and all input/output paths must
    stay within it. Without root, explicit absolute external inputs are supported.
    This function does not capture directory trees or assign acceptance semantics.
    """
    boundary = _root(root)
    store = _scoped(store_root, boundary)
    receipt = _scoped(receipt_path, boundary)
    _need(not _exists(receipt), f"Immutable receipt already exists: {receipt}")
    _need(not receipt.is_relative_to(store), "Receipt cannot live inside the object store")
    try:
        relative_store = Path(os.path.relpath(store, receipt.parent)).as_posix()
        metadata = json.loads(json.dumps(provenance, allow_nan=False))
    except (ValueError, TypeError) as error:
        raise EvidenceStoreError("Store/receipt require relative addressing and JSON provenance") from error
    inputs = []
    seen = set()
    for path in paths:
        source = _scoped(path, boundary)
        _need(not source.is_relative_to(store) and source != receipt,
              "Input cannot be a store object or the output receipt")
        if source not in seen:
            seen.add(source)
            inputs.append(source)
    _need(inputs, "At least one input file is required")
    entries = []
    for source in inputs:
        reference = _put(_read_checked(source), store)
        reference.update(source=source.relative_to(boundary).as_posix() if boundary else str(source),
                         provenance=metadata)
        entries.append(reference)
    result = {"schema": SCHEMA, "kind": KIND,
              "created_utc": dt.datetime.now(dt.timezone.utc).isoformat(),
              "store_root": relative_store, "object_format": OBJECT_FORMAT,
              "source_root": str(boundary) if boundary else None,
              "provenance": metadata, "input_count": len(entries),
              "object_count": len({row["raw_sha256"] for row in entries}), "entries": entries}
    # A race or tamper after a cache hit must not silently enter a new receipt.
    for entry in entries:
        read_object(entry, store, boundary)
    payload = (json.dumps(result, indent=2, sort_keys=True, allow_nan=False) + "\n").encode("utf-8")
    try:
        _publish(receipt, payload)
    except FileExistsError as error:
        raise EvidenceStoreError(f"Immutable receipt already exists: {receipt}") from error
    _need(_read_checked(receipt) == payload, "Receipt exact-byte readback differs")
    return verify_receipt(receipt, store, boundary)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--store-root", type=Path, default=Path(DEFAULT_STORE))
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--receipt", type=Path)
    mode.add_argument("--verify-receipt", type=Path)
    parser.add_argument("--input", type=Path, action="append", default=[])
    parser.add_argument("--input-manifest", type=Path, action="append", default=[],
                        help='JSON {"paths":[...]} or a path list; relative entries use --root/cwd')
    parser.add_argument("--root", type=Path)
    parser.add_argument("--provenance", help="Caller-provided provenance label; no acceptance semantics")
    parser.add_argument("--receipt-sha256", help="Trusted receipt pin for verification")
    args = parser.parse_args(argv)
    try:
        if args.verify_receipt:
            _need(not args.input and not args.input_manifest and args.provenance is None,
                  "Verification does not accept new inputs/provenance")
            receipt = verify_receipt(args.verify_receipt, args.store_root, args.root,
                                     expected_sha256=args.receipt_sha256)
            print(json.dumps({"verified": True, "receipt": str(args.verify_receipt),
                              "inputs": receipt["input_count"], "objects": receipt["object_count"]}))
            return 0
        inputs = list(args.input)
        _need(args.receipt_sha256 is None, "Receipt pin is a verification-only option")
        boundary = _root(args.root)
        for path in args.input_manifest:
            value = _json(_read_checked(_scoped(path, boundary)).decode("utf-8-sig"))
            if isinstance(value, dict):
                _need(set(value) == {"paths"}, "Input manifest supports only the paths field")
                value = value["paths"]
            _need(isinstance(value, list) and all(isinstance(item, str) for item in value),
                  "Input manifest must contain a path list")
            inputs.extend(Path(item) for item in value)
        receipt = preserve_inputs(inputs, args.store_root, args.receipt, args.root, args.provenance)
        print(json.dumps({"preserved": True, "receipt": str(args.receipt),
                          "receipt_sha256": _sha(_read_checked(_scoped(args.receipt, boundary))),
                          "inputs": receipt["input_count"], "objects": receipt["object_count"],
                          "cache_hits": sum(entry["cache_hit"] for entry in receipt["entries"])}))
        return 0
    except (EvidenceStoreError, OSError, UnicodeError, json.JSONDecodeError) as error:
        print(f"Evidence store rejected: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
