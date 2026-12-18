#!/usr/bin/env python3
"""Build Yumnei .ypkg packages from ypkgconf.ypcf."""
from __future__ import annotations
import argparse, fnmatch, hashlib, io, json, re, struct, tarfile
from pathlib import Path, PurePosixPath

MANIFEST = "ypkgmft.ymft"
HEADER = struct.Struct("<4sHHIQ32s")
MAGIC, VERSION = b"YPKG", 1
ARCHES = {"i686", "x86_64", "any"}

class PackageError(Exception):
    pass

def fail(message):
    raise PackageError(message)

def unquote(value):
    value=value.strip()
    if len(value)>=2 and value[0]==value[-1] and value[0] in ("'", '"'):
        return value[1:-1]
    if value.startswith(('"', "'")):
        return value[1:]
    return value

def safe_path(value):
    p=PurePosixPath(value)
    if p.is_absolute() or not p.parts or any(x in ("", ".", "..") for x in p.parts) or "\\" in value or ":" in value:
        fail("unsafe package path: "+repr(value))
    return str(p)

def yex_arch(path):
    import struct
    raw=path.read_bytes()
    fmt=struct.Struct("<4sHHHHQQQQQQII12s")
    if len(raw)<80: fail(f"{path}: truncated YEX header")
    h=fmt.unpack_from(raw)
    if h[0]!=b"YEX1" or h[1]!=1 or h[2]!=80 or h[4]!=0 or h[5]!=len(raw):
        fail(f"{path}: invalid YEX v1 header")
    if h[3]!=1: fail(f"{path}: unsupported YEX architecture")
    if h[6]<80 or h[6]+h[7]>len(raw) or not h[7] or h[10]>=h[7]:
        fail(f"{path}: invalid YEX code range")
    if h[8]+h[9]>len(raw) or h[8]<h[6]+h[7]:
        fail(f"{path}: invalid YEX data range")
    if h[11]>16*1024*1024 or not 65536<=h[12]<=8*1024*1024 or any(h[13]):
        fail(f"{path}: invalid YEX memory limits/reserved bytes")
    return h[3]

def parse_config(path):
    c={"name":path.stem.lower(),"version":"0.1.0","architecture":"any","description":"","dependencies":[],"usedir":"build","outpt":"pkgbld","rules":[]}
    # Each frame stores the parent activity and the result of its !if test.
    # !if dir == 0 means the directory is missing; !else is the existing-dir branch.
    frames=[]
    active=True
    lines=path.read_text(encoding="utf-8").splitlines()
    for n,raw in enumerate(lines,1):
        line=raw.strip()
        if not line or line.startswith("#"):
            continue
        opens=line.endswith("{")
        if opens:
            line=line[:-1].rstrip()

        # A closed !if block may be followed by !else. If not, discard it.
        if frames and frames[-1]["phase"]=="if_closed" and not line.startswith("!else"):
            frames.pop()
            active=frames[-1]["active"] if frames else True

        m=re.fullmatch(r"!if\\s+(dir|otp)\\s*==\\s*0",line)
        if m:
            parent_active=active
            variable=m.group(1)
            exists=(path.parent/c["usedir"]).is_dir() if variable=="dir" else (path.parent/c["outpt"]).is_dir()
            condition=not exists
            active=parent_active and condition
            frames.append({"parent":parent_active,"condition":condition,"phase":"if","active":active})
            continue

        if line.startswith("!else"):
            if not frames or frames[-1]["phase"]!="if_closed":
                fail(f"{path}:{n}: !else without a matching !if")
            frame=frames[-1]
            frame["phase"]="else"
            active=frame["parent"] and not frame["condition"]
            frame["active"]=active
            continue

        if line=="}":
            if not frames:
                fail(f"{path}:{n}: unmatched closing brace")
            frame=frames[-1]
            if frame["phase"]=="if":
                frame["phase"]="if_closed"
                active=frame["parent"]
            elif frame["phase"]=="else":
                frames.pop()
                active=frames[-1]["active"] if frames else True
            else:
                fail(f"{path}:{n}: unexpected closing brace")
            continue

        if line=="!cont":
            # Explicit continuation marker; preserve the current branch state.
            continue

        if not active:
            continue

        m=re.fullmatch(r"\\$(usedir|outpt|pkgname|version|arch|description|depends)\\s+(.+?)(?:\\s+#\\w+#)?",line)
        if m:
            key,val=m.groups(); val=unquote(val)
            key={"pkgname":"name","arch":"architecture"}.get(key,key)
            if key=="depends": c["dependencies"]=[x.strip() for x in val.split(",") if x.strip()]
            else: c[key]=val
            continue

        if line.startswith("!errcd "):
            code=int(line.split(None,1)[1])
            if code: fail(f"{path}:{n}: configuration returned error {code}")
            continue

        m=re.fullmatch(r"!cnvrt\\s+(.+?)\\s*->\\s*\\.yex",line)
        if m:
            # YEX is machine code for Yumnei's ABI, not a renamed host executable.
            c.setdefault("conversions",[]).append(unquote(m.group(1))); continue
        m=re.fullmatch(r"!pkgup\\s+(.+?)\\s*=>\\s*(.+)",line)
        if m:
            c["rules"].append((m.group(1).strip(),unquote(m.group(2)))); continue
        if line.startswith("printf(") and line.endswith(")"):
            message=unquote(line[7:-1]).replace("*dir*",c["usedir"]).replace("*otp*",c["outpt"])
            print(message)
            continue
        if line.startswith("!$ cln:") or line.startswith("rm -rf "):
            # Cleanup commands are deliberately not executed from package configs.
            continue
        fail(f"{path}:{n}: unknown directive {line!r}")

    if frames and frames[-1]["phase"]=="if_closed":
        frames.pop()
    if frames:
        fail(f"{path}: unterminated conditional block")
    if c["architecture"] not in ARCHES: fail("architecture must be i686, x86_64, or any")
    if not re.fullmatch(r"[a-z0-9][a-z0-9+._-]*",c["name"]): fail("invalid package name")
    if not c["version"]: fail("package version is empty")
    return c

def build(config_path):
    config_path=config_path.resolve()
    c=parse_config(config_path)
    root=config_path.parent
    source=(root/c["usedir"]).resolve()
    if not source.is_dir(): fail(f"input directory not found: {source}")
    if c.get("conversions"):
        host_bins=[p for p in source.rglob("*") if p.is_file() and p.suffix.lower() in (".exe",".com")]
        if host_bins:
            fail("cannot convert a host .exe/.com into YEX: YEX requires Yumnei-native machine code and its syscall ABI; compile the source for YEX first")
    files={}; records=[]
    if not c["rules"]: fail("configuration needs at least one !pkgup rule")
    for pattern,_output in c["rules"]:
        # Bare patterns (for example *.yex) are relative to $usedir.
        # Directory-qualified patterns (for example yinclude/*.hly or
        # build/*.a) are relative to the project directory, with $usedir
        # also accepted as a prefix for backwards compatibility.
        pattern_path=PurePosixPath(pattern.replace("\\\\","/"))
        search_roots=[source] if len(pattern_path.parts)==1 else [root,source]
        found=set()
        matches=[]
        for search_root in search_roots:
            for candidate in search_root.rglob("*"):
                if not candidate.is_file() or candidate.is_symlink():
                    continue
                try:
                    rel=candidate.relative_to(search_root).as_posix()
                except ValueError:
                    continue
                if fnmatch.fnmatch(rel,pattern) or (len(pattern_path.parts)==1 and fnmatch.fnmatch(candidate.name,pattern)):
                    resolved=candidate.resolve()
                    if resolved not in found:
                        found.add(resolved)
                        matches.append(candidate)
        matches=sorted(matches)
        if not matches: fail(f"no files match {pattern!r} (searched relative to {root} and {source})")
        for p in matches:
            if p.is_symlink(): fail(f"symlinks are not packageable: {p}")
            suffix=p.suffix.lower()
            if suffix==".yex":
                arch=yex_arch(p)
                if c["architecture"]=="i686" or arch!=1: fail("current YEX v1 runtime supports x86_64 only")
                arc="exp/"+p.name; dest="exf/"+p.name
            elif suffix in (".hly",".h",".hpp"):
                arc="ext/yinclude/"+p.name; dest="ess/yinclude/"+p.name
            elif suffix in (".a",".lib",".so"):
                arc="ext/ylib/"+p.name; dest="ess/ylib/"+p.name
            else:
                fail(f"unsupported payload type: {p.name}; expected .yex, include, or library")
            if arc in files: fail(f"duplicate package path: {arc}")
            data=p.read_bytes(); files[arc]=data
            records.append({"archive_path":arc,"install_path":dest,"size":len(data),"sha256":hashlib.sha256(data).hexdigest(),"mode":493 if arc.startswith("exp/") else 420})
    manifest={"format":"yumnei-ypkg","format_version":1,"name":c["name"],"version":c["version"],"architecture":c["architecture"],"description":c["description"],"dependencies":c["dependencies"],"files":sorted(records,key=lambda x:x["archive_path"])}
    output_dir=(root/c["outpt"]).resolve(); output_dir.mkdir(parents=True,exist_ok=True)
    requested=[target for _pattern,target in c["rules"]]
    if len(set(requested))>1: fail("all !pkgup rules must target the same .ypkg output")
    target=requested[0].replace("*otp*",str(output_dir))
    output=Path(target)
    if not output.is_absolute(): output=(root/output).resolve()
    if output.suffix!=".ypkg": fail("!pkgup output must end in .ypkg")
    if output_dir!=output.parent and output_dir not in output.parents:
        fail("!pkgup output must remain inside the configured output directory")
    buffer=io.BytesIO()
    with tarfile.open(fileobj=buffer,mode="w:gz") as tar:
        raw=json.dumps(manifest,indent=2,sort_keys=True).encode()
        info=tarfile.TarInfo(MANIFEST); info.size=len(raw); info.mode=0o644
        tar.addfile(info,io.BytesIO(raw))
        for name,data in sorted(files.items()):
            info=tarfile.TarInfo(name); info.size=len(data); info.mode=0o755 if name.startswith("exp/") else 0o644
            tar.addfile(info,io.BytesIO(data))
    payload=buffer.getvalue()
    digest=hashlib.sha256(payload).digest()
    output.write_bytes(HEADER.pack(MAGIC,VERSION,0,0,len(payload),digest)+payload)
    print(f"created {output} ({len(files)} files)")
    return output

def legacy_pack(directory, output):
    import zipfile
    root=directory.resolve()
    manifest_path=root/"yumnei-package.json"
    if not manifest_path.is_file(): fail(f"missing {manifest_path.name}")
    metadata=json.loads(manifest_path.read_text(encoding="utf-8"))
    entries=[]
    buffer=io.BytesIO()
    with zipfile.ZipFile(buffer,"w",compression=zipfile.ZIP_DEFLATED) as zf:
        for item in sorted(root.rglob("*")):
            if item.is_symlink(): fail("legacy package does not permit symlinks")
            if not item.is_file() or item==manifest_path: continue
            rel=safe_path(item.relative_to(root).as_posix())
            data=item.read_bytes()
            entries.append({"path":rel,"size":len(data),"sha256":hashlib.sha256(data).hexdigest(),"mode":item.stat().st_mode&0o777})
            zf.writestr(rel,data)
    metadata.update({"format":"ypkg","format_version":1,"files":entries})
    encoded=json.dumps(metadata,sort_keys=True,indent=2).encode()
    payload=buffer.getvalue()
    digest=hashlib.sha256(encoded+payload).digest()
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_bytes(HEADER.pack(MAGIC,VERSION,0,len(encoded),len(payload),digest)+encoded+payload)
    print(f"Created {output} ({len(entries)} files)")

def legacy_read(package):
    import zipfile
    raw=package.read_bytes()
    if len(raw)<HEADER.size: fail("truncated legacy YPKG")
    magic,version,flags,manifest_size,payload_size,digest=HEADER.unpack_from(raw)
    if magic!=MAGIC or version!=VERSION or flags or manifest_size<=0:
        fail("not a legacy YPKG container")
    if HEADER.size+manifest_size+payload_size!=len(raw): fail("invalid legacy package length")
    manifest=raw[HEADER.size:HEADER.size+manifest_size]
    payload=raw[HEADER.size+manifest_size:]
    if hashlib.sha256(manifest+payload).digest()!=digest: fail("legacy package integrity check failed")
    data=json.loads(manifest.decode("utf-8"))
    if data.get("format")!="ypkg" or data.get("format_version")!=1: fail("unsupported legacy package manifest")
    return data,payload

def legacy_verify(package):
    import zipfile
    manifest,payload=legacy_read(package)
    expected=set()
    with zipfile.ZipFile(io.BytesIO(payload),"r") as zf:
        if len(zf.namelist())!=len(set(zf.namelist())): fail("duplicate legacy archive entry")
        for item in manifest.get("files",[]):
            name=safe_path(item.get("path","")); expected.add(name)
            content=zf.read(name)
            if len(content)!=item.get("size") or hashlib.sha256(content).hexdigest()!=item.get("sha256"):
                fail(f"legacy payload checksum mismatch: {name}")
        if set(zf.namelist())!=expected: fail("legacy payload does not match manifest")
    print(f"Verified {manifest['name']} {manifest['version']} ({len(expected)} files)")

def legacy_extract(package,destination):
    import zipfile
    legacy_verify(package)
    manifest,payload=legacy_read(package)
    root=destination.resolve(); root.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(payload),"r") as zf:
        for item in manifest.get("files",[]):
            rel=PurePosixPath(safe_path(item["path"]))
            target=(root/Path(*rel.parts)).resolve()
            if target!=root and root not in target.parents: fail("legacy extraction path escapes destination")
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(zf.read(item["path"]))
            target.chmod(item.get("mode",0o644)&0o755)
    print(f"Extracted {manifest['name']} to {root}")

def main():
    p=argparse.ArgumentParser(prog="ypkg",description="Yumnei package builder")
    sub=p.add_subparsers(dest="command",required=True)
    b=sub.add_parser("build"); b.add_argument("config",nargs="?",type=Path,default=Path("ypkgconf.ypcf"))
    a=sub.add_parser("info"); a.add_argument("package",type=Path)
    pack=sub.add_parser("pack"); pack.add_argument("directory",type=Path); pack.add_argument("-o","--output",required=True,type=Path)
    for command in ("verify","inspect"):
        item=sub.add_parser(command); item.add_argument("package",type=Path)
    extract=sub.add_parser("extract"); extract.add_argument("package",type=Path); extract.add_argument("-C","--directory",required=True,type=Path)
    args=p.parse_args()
    try:
        if args.command=="build": build(args.config)
        elif args.command=="pack": legacy_pack(args.directory,args.output)
        elif args.command=="verify": legacy_verify(args.package)
        elif args.command=="inspect":
            manifest,_=legacy_read(args.package)
            print(f"{manifest['name']} {manifest['version']}")
            print(f"Architecture: {manifest.get('architecture','any')}")
            print(f"Description: {manifest.get('description','')}")
        elif args.command=="extract": legacy_extract(args.package,args.directory)
        else:
            raw=args.package.read_bytes()
            if len(raw)<HEADER.size: fail("truncated YPKG header")
            magic,ver,flags,mlen,plen,digest=HEADER.unpack_from(raw)
            payload=raw[HEADER.size:]
            if magic!=MAGIC or ver!=VERSION or flags or mlen or plen!=len(payload) or hashlib.sha256(payload).digest()!=digest: fail("invalid YPKG container")
            with tarfile.open(fileobj=io.BytesIO(payload),mode="r:gz") as tar:
                mf=tar.extractfile(MANIFEST)
                if mf is None: fail("missing ypkgmft.ymft")
                print(json.dumps(json.loads(mf.read()),indent=2))
    except (PackageError,OSError,ValueError,tarfile.TarError,json.JSONDecodeError) as e:
        p.exit(1,f"ypkg: error: {e}\n")

if __name__=="__main__": main()
