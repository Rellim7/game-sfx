# SPDX-License-Identifier: MIT
"""tools/build.py [studio] [emu] [guide] [install] [cheat]: the PC studio (dist/studio.html, one file), the browser FM-1 (dist/emu/) and the
interactive guide (dist/fm1.html, one file; made after emu), and the web installer (dist/install.html, one file, from
dist/firmware/game-sfx.fwsc), and the printable cheat sheet (dist/cheatsheet.html and .pdf).
FM1_BASE names an fm1-base checkout (with its bsp submodule), ZIG the Zig compiler; BUILD_DIR a short path to build in
(Windows: fm1-base's own paths are long)."""
import base64, json, os, re, runpy, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent
BASE = Path(os.environ["FM1_BASE"]).resolve()
ZIG = os.environ.get("ZIG", "zig")
TMP = Path(os.environ.get("BUILD_DIR", HERE / "build")).resolve()
DIST = HERE / "dist"
os.environ.setdefault("ZIG_GLOBAL_CACHE_DIR", str(TMP / "zig-cache"))

def studio():
    out = TMP / "studio"; out.mkdir(parents=True, exist_ok=True)
    app = HERE / "app"
    srcs = [HERE / "studio/studio.c", *(app / f for f in ("sfx.c", "recipes.c", "trims.c", "design.c"))]
    inc = [f"-I{d}" for d in (app, BASE / "include", BASE / "lib", BASE / "device")]
    cflags = ["-target", "wasm32-wasi", "-O2", "-ffp-contract=off", "-std=gnu99", "-Wall", "-Wno-unused-function", "-DPLAT_HOST", "-DPLAT_WEB"]
    def one(f):
        o = out / (f.stem + ".o")
        if o.exists() and o.stat().st_mtime > max(d.stat().st_mtime for d in (f, *app.glob("*.h"), *app.glob("*.inc"))):
            return o, 0, ""              # up to date
        r = subprocess.run([ZIG, "cc", *cflags, *inc, "-c", str(f), "-o", str(o)], capture_output=True, text=True)
        return o, r.returncode, r.stderr
    with ThreadPoolExecutor(5) as ex: res = list(ex.map(one, srcs))
    for o, rc, err in res:
        sys.stderr.write(err)
        if rc: raise SystemExit(f"studio: {o.stem}.c did not compile")
    wasm = out / "studio.wasm"
    r = subprocess.run([ZIG, "cc", "-target", "wasm32-wasi", "-mexec-model=reactor", "-O2", "-g0", "-Wl,--export-dynamic", "-Wl,--strip-all",
                        "-o", str(wasm), *(str(o) for o, _, _ in res), "-lm"], capture_output=True, text=True)
    sys.stderr.write(r.stderr)
    if r.returncode: raise SystemExit("studio: did not link")
    DIST.mkdir(exist_ok=True)
    page = HERE / "studio/index.html"
    if page.exists():
        html = page.read_text(encoding="utf8").replace("{{WASM}}", base64.b64encode(wasm.read_bytes()).decode())
        (DIST / "studio.html").write_text(html, encoding="utf8", newline="\n")
    print(f"studio   {wasm.stat().st_size} B wasm")

def emu():
    dst = TMP / "app"; dst.mkdir(parents=True, exist_ok=True)
    for f in (HERE / "app").iterdir():
        if f.is_file(): shutil.copy(f, dst / f.name)
    os.environ["ZIG"] = ZIG
    run0 = subprocess.run
    def run(cmd, *a, **k):
        if k.get("text"): k.setdefault("encoding", "utf-8")
        return run0(cmd, *a, **k)
    subprocess.run = run
    sys.path.insert(0, str(BASE / "tools")); sys.argv = ["build.py", str(dst), "--web"]
    try: runpy.run_path(str(BASE / "tools/build.py"), run_name="__main__")
    except SystemExit as e:
        if e.code: raise
    for d in ("emu", "fonts"):
        shutil.copytree(dst / "build" / d, DIST / d, dirs_exist_ok=True, ignore=shutil.ignore_patterns("o2", "web"))
    guide()

def guide():
    """dist/fm1.html: the interactive FM-1, one file: the firmware (dist/emu/app.wasm), fm1-base's panel and guide/."""
    page = HERE / "guide/index.html"
    if not page.exists(): return
    b64 = lambda f: base64.b64encode(f.read_bytes()).decode()
    html = page.read_text(encoding="utf8")
    for k, v in (("{{PANEL_JS}}", re.sub(r"^export\s+", "", (BASE / "web/fm1panel.js").read_text(encoding="utf8"), flags=re.M)),
                 ("{{MAP_JS}}", (HERE / "guide/map.js").read_text(encoding="utf8")), ("{{FONT}}", b64(DIST / "fonts/BarlowSemiCondensed-600.woff2")),
                 ("{{WASM}}", b64(DIST / "emu/app.wasm"))):
        assert html.count(k) == 1, k
        html = html.replace(k, v)
    (DIST / "fm1.html").write_text(html, encoding="utf8", newline="\n")
    print(f"guide    {len(html)} B")

def install():
    """dist/install.html: fm1-base's web installer (Web MIDI) with the firmware package inside, one file."""
    raw = (DIST / "firmware/game-sfx.fwsc").read_bytes()
    web = lambda f: (BASE / "web" / f).read_text(encoding="utf8")
    plain = lambda s: re.sub(r"^import .*?;\n", "", re.sub(r"^export\s+", "", s, flags=re.M), flags=re.M)
    product = "".join(chr((m - i - 1) & 0xFF) for i in range(20) if (m := raw[i * 0x30 + 0x2F]) != 0x7D)
    html = web("installer.html")
    def sub(a, b, n=1):
        nonlocal html
        assert html.count(a) == n, (a, html.count(a))
        html = html.replace(a, b)
    sub("https://github.com/hugelton/felucca-bsp/tree/main/tools", "https://github.com/jvitkauskas/m-flasher")
    sub("If the FM-1 no longer starts, a Mac can put the stock firmware back:", "If the FM-1 no longer starts, M-Flasher can put a firmware back:")
    sub("Installing can lose what {{NAME}} has saved.", "Installing replaces the firmware on the FM-1 now, and can lose what it has saved. This page can't back that up.")
    sub('href="../"', 'href="fm1.html"'); sub('"Back to {{NAME}}"', '"The interactive FM-1 guide"')
    sub("<main>\n", '<main>\n  <p class="small"><strong>GAME SFX 1.0, release candidate.</strong> Its test build runs on a real FM-1; this package itself has not been installed on one yet.</p>\n')
    meta = {"version": "1.0", "product": product, "pkg": "data:application/octet-stream;base64," + base64.b64encode(raw).decode(),
            "backup": False, "res": None, "boot": None}
    for k, v in (("RES_JA", "GAME SFX"), ("RES", "GAME SFX's data"), ("NAME", "GAME SFX"), ("LICENSE", "MIT and MPL-2.0"),
                 ("REPO_SHORT", "Rellim7/game-sfx"), ("REPO", "https://github.com/Rellim7/game-sfx"),
                 ("CREDITS", " GAME SFX is built on BIG SCREEN SFX by Patrick Kellogg (MIT).")):
        html = html.replace("{{" + k + "}}", v)
    sub("/*APP*/", "null"); sub("/*META*/", json.dumps(meta))
    sub("/*LIB*/", "\n".join(plain(web(f)) for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js")))
    assert not re.search(r"\{\{[A-Z_]+\}\}", html)
    (DIST / "install.html").write_text(html, encoding="utf8", newline="\n")
    print(f"install  {product}, {len(html)} B")

def cheat():
    """dist/cheatsheet.html and, with Chrome (CHROME names it), dist/cheatsheet.pdf"""
    subprocess.run(["node", str(HERE / "tools/cheatsheet.mjs")], check=True)
    chrome = os.environ.get("CHROME") or shutil.which("google-chrome") or r"C:\Program Files\Google\Chrome\Application\chrome.exe"
    if Path(chrome).exists():
        subprocess.run([chrome, "--headless=new", "--disable-gpu", f"--user-data-dir={TMP / 'chrome'}", "--no-pdf-header-footer",
                        f"--print-to-pdf={DIST / 'cheatsheet.pdf'}", (DIST / "cheatsheet.html").as_uri()], check=True, capture_output=True)

if __name__ == "__main__":
    what = sys.argv[1:] or ["studio", "emu"]
    if len(what) > 1:                    # both at once
        ps = [subprocess.Popen([sys.executable, __file__, w]) for w in what]
        raise SystemExit(max(p.wait() for p in ps))
    {"studio": studio, "emu": emu, "guide": guide, "install": install, "cheat": cheat}[what[0]]()
