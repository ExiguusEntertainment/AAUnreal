"""Fast temporary-fixture coverage; no project proof, native process, or Git writes."""
import concurrent.futures
import gzip
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import types
import unittest
from unittest import mock

SCRIPT = Path(__file__).resolve().parents[2] / "scripts/review_evidence_store.py"
SPEC = importlib.util.spec_from_file_location("review_evidence_store_test_module", SCRIPT)
store = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(store)


class ReviewEvidenceStoreTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="review-evidence-test-")
        self.addCleanup(self.temporary.cleanup)
        self.base = Path(self.temporary.name)
        self.root = self.base / "workspace"
        self.root.mkdir()
        self.objects = self.root / "objects"
        self.receipt = self.root / "runs/first/receipt.json"
        self.source = self.root / "source.bin"
        self.raw = (b"\x00\xffExact source and DLL bytes\r\n" * 1024) + b"\x00tail"
        self.source.write_bytes(self.raw)

    def preserve(self, receipt=None, paths=None):
        return store.preserve_inputs(paths or [self.source], self.objects,
                                     receipt or self.receipt, root=self.root,
                                     provenance={"stage": "test", "accepted": False})

    def object_path(self, receipt):
        return self.objects / receipt["entries"][0]["object"]

    def edit_receipt(self, change):
        value = json.loads(self.receipt.read_text(encoding="utf-8"))
        change(value)
        self.receipt.write_text(json.dumps(value), encoding="utf-8")

    def symlink(self, link, target, directory=False):
        try:
            link.symlink_to(target, target_is_directory=directory)
        except OSError as error:
            self.skipTest(f"OS account cannot create temporary symlinks: {error}")

    def test_roundtrip_relative_refs_and_cache_hit_does_not_recompress_or_copy(self):
        duplicate = self.root / "same-bytes.dll"
        duplicate.write_bytes(self.raw)
        first = self.preserve(paths=[self.source, duplicate, self.source])
        self.assertEqual(first["input_count"], 2)
        self.assertEqual(first["object_count"], 1)
        self.assertEqual(len(list(self.objects.rglob("*.gz"))), 1)
        self.assertFalse(list(self.receipt.parent.glob("*.gz")))
        entry = first["entries"][0]
        self.assertEqual(entry["source"], "source.bin")
        self.assertEqual(entry["provenance"]["stage"], "test")
        self.assertEqual(entry["raw_sha256"], hashlib.sha256(self.raw).hexdigest())
        packed = self.object_path(first).read_bytes()
        self.assertEqual(packed[:10], b"\x1f\x8b\x08\x00\x00\x00\x00\x00\x04\xff")
        self.assertEqual(gzip.decompress(packed), self.raw)
        with mock.patch.object(store, "_compress", side_effect=AssertionError("cache recompressed")):
            second = self.preserve(self.root / "runs/second/receipt.json")
        self.assertTrue(second["entries"][0]["cache_hit"])
        self.assertEqual(self.object_path(second).read_bytes(), packed)
        self.assertEqual(len(list(self.objects.rglob("*.gz"))), 1)
        self.assertEqual(store.read_object(entry, self.objects, self.root), self.raw)

    def test_empty_input_bytes_are_real_evidence_not_an_empty_receipt(self):
        self.source.write_bytes(b"")
        value = self.preserve()
        self.assertEqual(value["entries"][0]["raw_bytes"], 0)
        self.assertEqual(store.read_object(value["entries"][0], self.objects, self.root), b"")
        with self.assertRaises(store.EvidenceStoreError):
            store.preserve_inputs([], self.objects, self.root / "empty.json", self.root)

    def test_corruption_rejected_and_existing_object_never_overwritten(self):
        value = self.preserve()
        obj = self.object_path(value)
        damaged = bytearray(obj.read_bytes())
        damaged[len(damaged) // 2] ^= 0x80
        obj.write_bytes(damaged)
        with self.assertRaises(store.EvidenceStoreError):
            store.verify_receipt(self.receipt, self.objects, self.root)
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve(self.root / "runs/second.json")
        self.assertEqual(obj.read_bytes(), damaged)

    def test_valid_gzip_repack_is_detected_by_pinned_archive_hash(self):
        value = self.preserve()
        self.object_path(value).write_bytes(gzip.compress(self.raw, compresslevel=1, mtime=123))
        with self.assertRaises(store.EvidenceStoreError):
            store.verify_receipt(self.receipt, self.objects, self.root)

    def test_receipt_is_exclusive_even_for_different_new_inputs(self):
        self.preserve()
        original = self.receipt.read_bytes()
        original_objects = list(self.objects.rglob("*.gz"))
        self.source.write_bytes(b"different")
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve()
        self.assertEqual(self.receipt.read_bytes(), original)
        self.assertEqual(list(self.objects.rglob("*.gz")), original_objects)

    def test_simultaneous_writers_publish_one_complete_shared_object(self):
        def write(index):
            return self.preserve(self.root / f"runs/concurrent-{index}.json")
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as executor:
            values = list(executor.map(write, range(8)))
        self.assertEqual(len(list(self.objects.rglob("*.gz"))), 1)
        self.assertEqual(len({v["entries"][0]["archive_sha256"] for v in values}), 1)
        self.assertEqual(sum(v["entries"][0]["cache_hit"] for v in values), 7)
        self.assertFalse(list(self.objects.rglob("*.tmp")))
        for index in range(8):
            store.verify_receipt(self.root / f"runs/concurrent-{index}.json", self.objects, self.root)

    def test_noncanonical_object_reference_cannot_escape(self):
        self.preserve()
        self.edit_receipt(lambda value: value["entries"][0].update(object="../../outside.gz"))
        with self.assertRaises(store.EvidenceStoreError):
            store.verify_receipt(self.receipt, self.objects, self.root)

    def test_source_store_and_receipt_paths_cannot_escape_root(self):
        outside = self.base / "outside.bin"
        outside.write_bytes(b"outside")
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve(paths=[outside])
        with self.assertRaises(store.EvidenceStoreError):
            store.preserve_inputs([self.source], self.base / "objects", self.receipt, self.root)
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve(self.base / "receipt.json")

    def test_source_symlink_is_rejected(self):
        outside = self.base / "outside.bin"
        outside.write_bytes(b"not authorized through a link")
        link = self.root / "linked.bin"
        self.symlink(link, outside)
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve(paths=[link])
        self.assertFalse(self.objects.exists())

    def test_object_symlink_is_rejected_even_when_target_has_correct_bytes(self):
        value = self.preserve()
        obj = self.object_path(value)
        outside = self.base / "valid-outside.gz"
        outside.write_bytes(obj.read_bytes())
        obj.unlink()
        self.symlink(obj, outside)
        with self.assertRaises(store.EvidenceStoreError):
            store.verify_receipt(self.receipt, self.objects, self.root)

    def test_store_or_receipt_parent_symlink_cannot_write_outside(self):
        outside = self.base / "outside"
        outside.mkdir()
        self.symlink(self.objects, outside, directory=True)
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve()
        self.assertFalse(list(outside.iterdir()))
        self.objects.unlink()
        linked_parent = self.root / "linked-receipts"
        self.symlink(linked_parent, outside, directory=True)
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve(linked_parent / "receipt.json")
        self.assertFalse(list(outside.iterdir()))

    def test_windows_junction_reparse_attribute_is_rejected(self):
        regular = types.SimpleNamespace(st_mode=0o100600, st_file_attributes=0)
        reparse = types.SimpleNamespace(st_mode=0o040700, st_file_attributes=0x400)
        self.assertFalse(store._is_link(regular))
        self.assertTrue(store._is_link(reparse))

    @unittest.skipUnless(os.name == "nt", "Windows junction fixture")
    def test_actual_windows_junction_cannot_escape_for_input_or_store(self):
        # Mount-point junctions do not need the symbolic-link privilege denied on
        # some Windows accounts. Both ends stay in this test's disposable tree.
        import ctypes
        from ctypes import wintypes

        outside = self.base / "junction-target"
        outside.mkdir()
        (outside / "source.bin").write_bytes(self.raw)
        link = self.root / "junction"
        link.mkdir()
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        create = kernel.CreateFileW
        create.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                           wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
        create.restype = wintypes.HANDLE
        control = kernel.DeviceIoControl
        control.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPVOID,
                            wintypes.DWORD, wintypes.LPVOID, wintypes.DWORD,
                            ctypes.POINTER(wintypes.DWORD), wintypes.LPVOID]
        control.restype = wintypes.BOOL
        close = kernel.CloseHandle
        close.argtypes = [wintypes.HANDLE]
        close.restype = wintypes.BOOL
        handle = create(str(link), 0x40000000, 0, None, 3, 0x02200000, None)
        self.assertNotEqual(handle, wintypes.HANDLE(-1).value)
        substitute = ("\\??\\" + str(outside)).encode("utf-16-le")
        printable = str(outside).encode("utf-16-le")
        paths = substitute + b"\0\0" + printable + b"\0\0"
        payload = struct.pack("<IHHHHHH", 0xA0000003, 8 + len(paths), 0,
                              0, len(substitute), len(substitute) + 2, len(printable)) + paths
        buffer = ctypes.create_string_buffer(payload)
        returned = wintypes.DWORD()
        try:
            self.assertTrue(control(handle, 0x000900A4, buffer, len(payload), None, 0,
                                    ctypes.byref(returned), None), ctypes.get_last_error())
        finally:
            close(handle)
        self.assertTrue(store._is_link(os.lstat(link)))
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve(paths=[link / "source.bin"])
        with self.assertRaises(store.EvidenceStoreError):
            store.preserve_inputs([self.source], link / "objects", self.receipt, self.root)
        with self.assertRaises(store.EvidenceStoreError):
            self.preserve(link / "receipt.json")
        self.assertEqual([path.name for path in outside.iterdir()], ["source.bin"])

    def test_simulated_digest_collision_is_verified_byte_for_byte(self):
        # A stubbed digest tests collision handling; no hash attack is performed.
        with mock.patch.object(store, "_sha", return_value="0" * 64):
            value = self.preserve()
            obj = self.object_path(value)
            packed = obj.read_bytes()
            self.source.write_bytes(b"different bytes under the simulated digest")
            with self.assertRaises(store.EvidenceStoreError):
                self.preserve(self.root / "collision.json")
            self.assertEqual(obj.read_bytes(), packed)

    def test_trusted_receipt_pin_and_deleted_source(self):
        self.preserve()
        pin = hashlib.sha256(self.receipt.read_bytes()).hexdigest()
        self.source.unlink()
        store.verify_receipt(self.receipt, self.objects, self.root, expected_sha256=pin)
        self.edit_receipt(lambda value: value.update(provenance="modified metadata"))
        with self.assertRaises(store.EvidenceStoreError):
            store.verify_receipt(self.receipt, self.objects, self.root, expected_sha256=pin)

    def test_manifest_cli_and_verify_cli(self):
        manifest = self.root / "inputs.json"
        manifest.write_text(json.dumps({"paths": ["source.bin"]}), encoding="utf-8")
        base = [sys.executable, "-B", str(SCRIPT), "--store-root", str(self.objects),
                "--root", str(self.root)]
        first = subprocess.run(base + ["--receipt", str(self.receipt), "--input-manifest",
                                       str(manifest), "--provenance", "NativeIteration:Fixture"],
                               capture_output=True, text=True)
        self.assertEqual(first.returncode, 0, first.stderr)
        report = json.loads(first.stdout)
        second = subprocess.run(base + ["--verify-receipt", str(self.receipt),
                                        "--receipt-sha256", report["receipt_sha256"]],
                                capture_output=True, text=True)
        self.assertEqual(second.returncode, 0, second.stderr)
        self.assertTrue(json.loads(second.stdout)["verified"])

    def test_malformed_receipt_sizes_and_duplicate_json_keys_rejected(self):
        self.preserve()
        original = self.receipt.read_bytes()
        self.edit_receipt(lambda value: value["entries"][0].update(raw_bytes=[]))
        with self.assertRaises(store.EvidenceStoreError):
            store.verify_receipt(self.receipt, self.objects, self.root)
        self.receipt.write_bytes(b'{"schema":1,"schema":1}')
        with self.assertRaises(store.EvidenceStoreError):
            store.verify_receipt(self.receipt, self.objects, self.root)
        self.receipt.write_bytes(original)
        store.verify_receipt(self.receipt, self.objects, self.root)


if __name__ == "__main__":
    unittest.main()
