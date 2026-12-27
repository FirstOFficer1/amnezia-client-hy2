import hashlib
import os
import pathlib
import re
import sys
import zipfile
from urllib.parse import urlsplit

def apk_client(path):
    with zipfile.ZipFile(path) as apk:
        return apk.read("lib/arm64-v8a/libAmneziaVPN_arm64-v8a.so")

groups = {
    "PROD_S3_ENDPOINT": "629430de5ad01e81a6f7d12623f41448e05668929b1e31884401bc0dfdfa81c5",
    "FALLBACK_S3_ENDPOINT": "c4d9ea102ddefc471c6bd4586426e270e0e95ad523de207e66d9c0bfda489103",
}
source = pathlib.Path(sys.argv[1])
if source.is_dir():
    clients = (p.read_bytes() for p in source.rglob("*.exe"))
    data = next(b for b in clients if b"HY2_STAGE_ATTACH" in b)
else:
    data = apk_client(source)
if len(sys.argv) == 3:
    strings = {hashlib.sha256(s).hexdigest(): s for s in re.findall(rb"https://[ -~]{10,1024}", data) if b", https://" in s}
    for name, digest in groups.items():
        raw = strings.get(digest)
        if not raw:
            sys.exit("Pinned storage list differs from the upstream release: " + name)
        value = raw.decode("ascii")
        for entry in value.split(", "):
            url = urlsplit(entry)
            if url.scheme != "https" or not url.hostname or url.username or url.password or url.query or url.fragment:
                sys.exit("Unexpected storage endpoint format")
        print("::add-mask::" + value)
        with open(sys.argv[2], "a", encoding="utf-8") as output:
            print(name + "=" + value, file=output)
else:
    for name, digest in groups.items():
        value = os.environ[name].encode("ascii")
        if hashlib.sha256(value).hexdigest() != digest or value not in data:
            sys.exit("Missing pinned endpoints in package: " + name)
    print("Both pinned AGW storage groups verified")
