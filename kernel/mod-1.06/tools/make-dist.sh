#!/bin/sh
# The 1.06 mod kernel's release folder: both languages built from clean,
# named by version, with their checksums, a README and a zip.
#
#   kernel/mod-1.06/tools/make-dist.sh [FIRMWARE.gb ...]
#
# Writes dist/k1.06-mod-<version>/ (ignored):
#   ezgb-k1.06-mod-<version>-en.dat    the English kernel
#   ezgb-k1.06-mod-<version>-zh.dat    the Chinese one
#   manifest.json                      version, commit, size and checksums
#   README.txt                         kernel/mod-1.06/release-README.txt filled in
#   ezgb-k1.06-mod-<version>.zip       all of the above
# A firmware updater given on the command line is copied in under its own
# name and listed in the manifest and the README.
#
# The version is kernel/mod-1.06/VERSION. The build is the release one
# (never DEBUG=1), from clean, so nothing stale is linked. Stops when the
# tree has changes that are not committed; DIRTY=1 goes on and says so in
# the manifest. GBDK2020=<gbdk folder> as for make mod-1.06.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
repo=$(cd "$here/../.." && pwd)
ver=$(head -1 "$here/VERSION")
gbdk=${GBDK2020:-$repo/tools/gbdk-2020-4.5.0/gbdk}
name=ezgb-k1.06-mod-$ver
out=$repo/dist/k1.06-mod-$ver

dirty=
[ -z "$(git -C "$repo" status --porcelain)" ] || dirty=1
if [ -n "$dirty" ] && [ "${DIRTY:-0}" = 0 ]; then
    echo "uncommitted changes: commit first, or DIRTY=1" >&2; exit 1
fi
commit=$(git -C "$repo" rev-parse HEAD)

for lang in en zh; do
    make -s -C "$here" GBDK="$gbdk" LANG=$lang clean
    rm -f "$here/release/$lang/ezgb.dat"
    mkdir -p "$here/build"
    make -s -C "$here" GBDK="$gbdk" LANG=$lang all > "$here/build/dist-$lang.log" 2>&1 \
        || { tail -20 "$here/build/dist-$lang.log" >&2; exit 1; }
    # lcc can fail a link and still return 0
    [ -f "$here/release/$lang/ezgb.dat" ] || { grep -i "undefined\|error" "$here/build/dist-$lang.log" >&2; echo "$lang: no ezgb.dat" >&2; exit 1; }
done

rm -rf "$out"; mkdir -p "$out"
cp "$here/release/en/ezgb.dat" "$out/$name-en.dat"
cp "$here/release/zh/ezgb.dat" "$out/$name-zh.dat"
for f in "$@"; do cp "$f" "$out/"; done

python3 - "$out" "$name" "$ver" "$commit" "${dirty:-0}" "$here/release-README.txt" "$@" <<'PY'
import hashlib, json, pathlib, sys
out, name, ver, commit, dirty, tmpl = pathlib.Path(sys.argv[1]), *sys.argv[2:6], pathlib.Path(sys.argv[6])
firmware = [pathlib.Path(f).name for f in sys.argv[7:]]


def entry(f, **more):
    d = (out / f).read_bytes()
    return {"file": f, "size": len(d), "md5": hashlib.md5(d).hexdigest(),
            "sha1": hashlib.sha1(d).hexdigest(), **more}


kernels = [entry(f"{name}-en.dat", language="en"), entry(f"{name}-zh.dat", language="zh")]
for k in kernels:
    d = (out / k["file"]).read_bytes()
    # a kernel is whole banks, MBC1, titled EZGB, and never the debug build
    assert len(d) % 0x4000 == 0 and d[0x134:0x138] == b"EZGB" and d[0x147] == 1, k["file"]
    assert b"DEBUG" not in d, f"{k['file']}: a debug build"
manifest = {"name": "EZ Flash Jr kernel 1.06 mod", "version": ver, "commit": commit,
            "kernels": kernels, "firmware": [entry(f) for f in firmware]}
if dirty != "0":
    manifest["uncommitted_changes"] = True
(out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


def table(rows):
    return "\n".join(f"  {r['file']}\n    md5:   {r['md5']}\n    sha1:  {r['sha1']}\n" for r in rows).rstrip()


text = tmpl.read_text().replace("@VERSION@", ver).replace("@NAME@", name).replace("@COMMIT@", commit[:7])
text = text.replace("@KERNELS@", table(kernels))
text = text.replace("@FIRMWARE@", table(manifest["firmware"]) if firmware else "  none in this folder")
assert "@" not in text.replace("@lukesau", ""), "release-README.txt: a placeholder is left"
(out / "README.txt").write_text(text)
for k in kernels:
    print(f"{k['md5']}  {k['file']}")
PY

rm -f "$out/$name.zip"
(cd "$out" && zip -q -X "$name.zip" *.dat README.txt manifest.json $(for f in "$@"; do basename "$f"; done))
echo "$out"
