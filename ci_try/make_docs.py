"""TEMPORARY: documents with a good and with an incomplete formula, and the names of the files."""
import glob, os, shutil, sqlite3, sys

out = sys.argv[1]
source = glob.glob("tests/data_*/test_*.ctb")[0]
for name, text in (("good", None), ("bare", "$x^2$")):
    path = os.path.join(out, name + ".ctb")
    shutil.copy(source, path)
    if text:
        db = sqlite3.connect(path)
        n = db.execute("update image set png=? where filename like '%ct_special.tex'", (text.encode(),)).rowcount
        db.commit()
        db.close()
        assert n > 0
