"""TEMPORARY: run latex as the installed CherryTree does and show what it says."""
import glob, os, subprocess, sys, tempfile

bin_dir, label = os.path.normpath(sys.argv[1]), sys.argv[2]
bundled = len(sys.argv) < 4
env = dict(os.environ)
if bundled:
    env["TEXMFROOT"] = os.path.join(os.path.dirname(bin_dir), "share").replace("\\", "/")
    env["PATH"] += ";" + bin_dir
TEX = r"""\documentclass{article}
\pagestyle{empty}
\usepackage{amsmath}
\begin{document}
\begin{align*}
f(x) &= x^2\\
g(x) &= \frac{1}{x}\\
F(x) &= \int^a_b \frac{1}{3}x^3
\end{align*}
\end{document}"""
out = [f"TMP={env.get('TMP')} HOME={env.get('HOME')}", "TEX vars: " + str({k: v for k, v in env.items() if "TEX" in k.upper()})]


def run(command, cwd):
    done = subprocess.run(command, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
    return done.returncode, done.stdout.decode("utf-8", "replace")[-1500:]


for title, extra in (("as CherryTree", "--cnf-line=openin_any=p --cnf-line=openout_any=p"), ("without the limits", "")):
    cwd = tempfile.mkdtemp(prefix=".")
    with open(os.path.join(cwd, "1-1-1-__ct_special.tex"), "w", newline="\n") as tex:
        tex.write(TEX)
    formats = f' --cnf-line=TEXFORMATS="{bin_dir}"' if bundled else ""
    exe = os.path.join(bin_dir, "latex.exe") if bundled else "latex.exe"
    code, text = run(f'"{exe}" --interaction=batchmode -no-shell-escape {extra}{formats} -output-directory=. 1-1-1-__ct_special.tex', cwd)
    out.append(f"== {title}: exit code {code} cwd={cwd}\n{text}")
    for log in glob.glob(os.path.join(cwd, "*.log")):
        out.append("-- log: " + open(log, encoding="utf-8", errors="replace").read()[-1800:])
    dvi = os.path.join(cwd, "1-1-1-__ct_special.dvi")
    if os.path.exists(dvi):
        dvipng = os.path.join(bin_dir, "dvipng.exe") if bundled else "dvipng.exe"
        code, text = run(f'"{dvipng}" -q -T tight -D 200 {dvi} -o {dvi[:-3]}png', bin_dir if bundled else None)
        out.append(f"-- dvipng: exit code {code} {text} png: {os.path.exists(dvi[:-3] + 'png')}")
text = "\n".join(out)
sys.stdout.reconfigure(encoding="utf-8")
print(f"::notice title=LaTeX {label}::" + text.replace("%", "%25").replace("\r", "").replace("\n", "%0A"))
