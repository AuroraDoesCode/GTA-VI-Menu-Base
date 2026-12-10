# Legacy crossmap reference

The supplied header is preserved byte-for-byte as `crossmap.original.txt` for offline reference only. It is not a compiled header or a runtime dependency.

Static inspection: declared count 6593; actual count 6593; distinct hashes 6593; zero values 0.

SHA-256: `2750af12cc441ca45f1588e24a5ea8524de79af7cfac6f87f62577bfefa3d471`

The existing Legacy dictionary has a different entry count (6568). Ordering correspondence, game build compatibility and the provenance/licensing of the supplied header have not been established. Retain applicable original notices and verify permission before distribution. No handler caching, native execution, or game pointer access has been added.

## Repeatable audit

From the project root, run `python tools/audit_legacy_reference.py --json` (Python 3.10+). This checks the archived bytes, count, hexadecimal syntax, duplicates and zero entries. The audit is also registered with CTest if Python is available. It reports aggregate integrity only; it does not match indices against the SDK dictionary, resolve addresses, execute game code or assert runtime compatibility.
