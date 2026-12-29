"""Validate artifacts and overlay only allowlisted paths, never delete other apps."""
import hashlib
import html
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import tarfile
from registry import APPS, owns, preview_slug

STATE = "fastlane-releases.json"
PREVIEW = "preview"
MAX_SITE = 940 * 1024 * 1024  # Pages site limit is 1 GB; fail closed.

def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def inventory(path):
    result = {}
    if not path.is_dir() or path.is_symlink(): raise ValueError(f"Bad directory: {path}")
    for p in sorted(path.rglob("*")):
        if p.is_symlink(): raise ValueError(f"Symlink forbidden: {p}")
        if p.is_file(): result[p.relative_to(path).as_posix()] = digest(p)
        elif not p.is_dir(): raise ValueError(f"Nonregular file: {p}")
    return result

def validate_payload(payload, name):
    files = inventory(payload)
    if not files or any(not owns(name, f) for f in files): raise ValueError("Unexpected candidate path")
    for path in APPS[name].required:
        if path not in files or (payload/path).stat().st_size==0: raise ValueError("Missing or empty "+path)
    return files

def seal(candidate,name,sha):
    if not re.fullmatch(r"[a-f0-9]{40}",sha):raise ValueError("Invalid source SHA")
    manifest={"version":1,"app":name,"sha":sha,"files":validate_payload(candidate/"payload",name)}
    (candidate/"manifest.json").write_text(json.dumps(manifest,sort_keys=True)+"\n")

def verify(candidate,name,sha):
    if set(p.name for p in candidate.iterdir())!={"manifest.json","payload"}:raise ValueError("Unexpected artifact")
    if (candidate/"manifest.json").is_symlink():raise ValueError("Symlink manifest")
    data=json.loads((candidate/"manifest.json").read_text())
    actual={"version":1,"app":name,"sha":sha,"files":validate_payload(candidate/"payload",name)}
    if data!=actual:raise ValueError("Candidate manifest mismatch")
    return candidate/"payload"

def unpack_baseline(archive,dest):
    dest.mkdir()
    with tarfile.open(archive) as tar:
        seen=set()
        total=0
        for member in tar.getmembers():
            path=PurePosixPath(member.name)
            if path.is_absolute() or ".." in path.parts or not (member.isfile() or member.isdir()):
                raise ValueError("Unsafe baseline member: "+member.name)
            normalized=path.as_posix()
            if normalized in seen and member.isfile():raise ValueError("Duplicate baseline path")
            seen.add(normalized)
            total+=member.size
            if total>MAX_SITE:raise ValueError("Published baseline exceeds safe size")
        tar.extractall(dest, filter="data")
    files=inventory(dest)
    if "index.html" not in files or "engine.js" not in files:raise ValueError("Incomplete published baseline")
    return files

def load_state(site):
    path=site/STATE
    if not path.exists():return {"version":1,"stable":{},"previews":{}}
    data=json.loads(path.read_text())
    if data.get("version")!=1 or not isinstance(data.get("stable"),dict) or not isinstance(data.get("previews"),dict):
        raise ValueError("Unknown release index")
    return data

def update_links(index,links):
    # Preserve the actual last-published root, not an old README or template.
    if not index.is_file():return
    page=index.read_text()
    added=[]
    for href,label in links:
        if not re.search(r'href=["\']'+re.escape(href)+r'["\']',page):
            added.append(f'<a href="{html.escape(href)}">{html.escape(label)}</a>')
    if not added:return
    fragment='<p class="fastlane-links">'+" · ".join(added)+"</p>"
    if "</main>" in page:page=page.replace("</main>",fragment+"\n</main>",1)
    elif "</body>" in page:page=page.replace("</body>",fragment+"\n</body>",1)
    else:page+=fragment
    index.write_text(page)

def carry_links(old, new):
    # Root DOOM build may regenerate index.html; retain every prior local app link.
    anchors = re.findall(r'<a\b[^>]*href=["\']([^"\']+)["\'][^>]*>(.*?)</a>',old, re.I|re.S)
    local=[]
    for href,label in anchors:
        if re.fullmatch(r"[a-z0-9-]+/",href):
            local.append((href,html.unescape(re.sub(r"<[^>]*>","",label))))
    update_links(new,local)

def isolate_preview(dest, payload, slug):
    # Preview saves use their own keys/db names. Same origin is NOT a security
    # boundary; only owner-controlled branches may publish preview HTML.
    script=(Path(__file__).with_name("preview-storage.js")).read_text()
    prefix=json.dumps("pocketos.preview."+slug+".")
    for relative in inventory(payload):
        if not relative.endswith(".html"):continue
        path=dest/relative
        page=path.read_text()
        m=re.search(r"<head\b[^>]*>",page,re.I)
        # Some original single-file pages omit the head.
        block="<script>"+script.replace("__FASTLANE_PREFIX__",prefix)+"</script>\n"
        if m:page=page[:m.end()]+block+page[m.end():]
        else:
            d=re.match(r"(?is)\s*<!doctype[^>]*>",page)
            at=d.end() if d else 0
            page=page[:at]+block+page[at:]
        path.write_text(page)

def overlay(site,candidate,name,sha,branch,run_id,state):
    payload=verify(candidate,name,sha)
    slug=None if branch=="main" else preview_slug(branch)
    if branch!="main" and not slug:raise ValueError("Unauthorized preview namespace")
    dest=site if not slug else site/PREVIEW/slug
    dest.mkdir(parents=True,exist_ok=True)
    records=state["stable"] if not slug else state["previews"].setdefault(slug,{})
    old_index=(dest/"index.html").read_text() if (dest/"index.html").is_file() else ""
    for top in APPS[name].outputs:
        target=dest/top
        source=payload/top
        if not source.exists():raise ValueError("Missing output "+top)
        if target.is_dir():shutil.rmtree(target)
        elif target.exists():target.unlink()
        if source.is_dir():shutil.copytree(source,target)
        else:shutil.copy2(source,target)
    if slug:
        isolate_preview(dest,payload,slug)
        if not (dest/"index.html").exists():
            (dest/"index.html").write_text('<!doctype html><meta charset="utf-8"><title>Labs preview</title><h1>Labs preview</h1><p><a href="../../">Stable Labs</a></p>\n')
    if name=="doom" and old_index:carry_links(old_index,dest/"index.html")
    update_links(dest/"index.html",APPS[name].links)
    records[name]={"sha":sha,"run":int(run_id)}
    return (PREVIEW+"/"+slug+"/" if slug else "")+(APPS[name].links[0][0] if APPS[name].links else "")

def write_state(site,state):
    (site/STATE).write_text(json.dumps(state,indent=2,sort_keys=True)+"\n")

def allowed_changes(before,after,overlays):
    changed={p for p in before.keys()|after.keys() if before.get(p)!=after.get(p)}
    permitted={STATE}
    for name,branch in overlays:
        slug=preview_slug(branch)
        prefix=f"{PREVIEW}/{slug}/" if slug else ""
        permitted.add(prefix+"index.html")
        for path in changed:
            if path.startswith(prefix) and owns(name,path[len(prefix):]):permitted.add(path)
    unexpected=changed-permitted
    if unexpected:raise ValueError("Unrelated published paths changed: "+repr(sorted(unexpected)))
    # Never accept deletion of previous stable app entrypoints.
    for path in before:
        if path.endswith("/index.html") and not path.startswith(PREVIEW+"/") and path not in after:
            raise ValueError("Existing iPad link deleted: "+path)

def verify_size(site):
    size=sum(p.stat().st_size for p in site.rglob("*") if p.is_file())
    if size>MAX_SITE:raise ValueError("Pages package would exceed safe public hosting size; prune explicitly")
    return size
