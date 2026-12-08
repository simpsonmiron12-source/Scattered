#!/usr/bin/env python3
"""Builds docs/manual/Scattered-Manual.html (OCR Audio purple/black style, logo embedded) from the Markdown manual.
Run after editing docs/manual/Scattered-Manual.md:   python tools/make-manual.py   (needs: pip install markdown)"""
import base64, os, re, markdown

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
src = os.path.join(ROOT, "docs", "manual", "Scattered-Manual.md")
out = os.path.join(ROOT, "docs", "manual", "Scattered-Manual.html")
logo = base64.b64encode(open(os.path.join(ROOT, "assets", "ocr_crown_purple.png"), "rb").read()).decode()
version = re.search(r"project\(Scattered VERSION ([0-9.]+)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)

body = markdown.markdown(open(src, encoding="utf-8").read(), extensions=["tables"])
html = f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Scattered Manual - OCR Audio</title>
<style>
  :root {{ --bg:#07060b; --panel:#120c1c; --edge:#2a1940; --purple:#7b2cbf; --glow:#c77dff; --text:#e8dcff; --dim:#8c7aa8; }}
  * {{ box-sizing: border-box; }}
  body {{ margin:0; background: radial-gradient(1200px 600px at 50% -200px, #1d0f33, var(--bg)); color:var(--text);
         font: 15px/1.6 -apple-system, "Segoe UI", Inter, Roboto, sans-serif; }}
  header {{ display:flex; align-items:center; gap:18px; padding:28px max(24px, calc(50% - 440px)); border-bottom:1px solid var(--edge); }}
  header img {{ width:72px; filter: drop-shadow(0 0 14px rgba(199,125,255,.7)); }}
  header .brand {{ letter-spacing:.35em; color:var(--glow); font-weight:700; font-size:12px; }}
  header .name {{ font-size:34px; font-weight:800; background:linear-gradient(#fff, var(--glow)); -webkit-background-clip:text; background-clip:text; color:transparent; }}
  header .ver {{ color:var(--dim); font-size:12px; }}
  main {{ max-width:880px; margin:0 auto; padding:8px 24px 64px; }}
  h1 {{ display:none; }}
  h2 {{ margin-top:42px; padding-bottom:6px; border-bottom:1px solid var(--edge); color:#fff; font-size:22px; }}
  h2::before {{ content:""; display:inline-block; width:8px; height:8px; margin-right:10px; border-radius:50%;
               background:var(--glow); box-shadow:0 0 10px var(--glow); vertical-align:middle; }}
  strong {{ color:#fff; }}
  code {{ background:#0d0913; border:1px solid var(--edge); padding:1px 6px; border-radius:4px; font-size:13px; color:#e4b8ff; }}
  table {{ width:100%; border-collapse:collapse; margin:14px 0; background:var(--panel); border-radius:8px; overflow:hidden; }}
  th {{ text-align:left; background:#1c1228; color:var(--glow); font-size:12px; letter-spacing:.06em; text-transform:uppercase; }}
  th, td {{ padding:9px 12px; border-bottom:1px solid var(--edge); vertical-align:top; }}
  li {{ margin:4px 0; }}
  hr {{ border:0; border-top:1px solid var(--edge); margin:28px 0; }}
  a {{ color:var(--glow); }}
</style></head>
<body>
<header><img src="data:image/png;base64,{logo}" alt="OCR Audio">
  <div><div class="brand">OCR AUDIO</div><div class="name">Scattered</div><div class="ver">User Manual - version {version}</div></div>
</header>
<main>
{body}
</main></body></html>
"""
open(out, "w", encoding="utf-8").write(html)
print("Wrote", out)
