---
title: Opening existing notes
nav_order: 3
---

# Opening existing notes

CherryTree DocModel opens documents made with the original CherryTree. Make a copy in its own format before you edit them.

{: .warning }
Saving writes to the file you opened, even when it belongs to the original CherryTree. Autosave is on by default and saves changes every 10 minutes. Use **Save As** before you change anything.

## Make a copy first

1. Open your document with **File > Open File** (`Ctrl+O`). A message tells you that the format is a legacy one and which format to save it as.
2. Choose **File > Save As** (`Ctrl+Shift+S`) before you edit anything.
3. Choose a storage type and press **OK**.
4. Choose a name and a folder, and save.

From then on you work in the new file. The original file stays as it was, and the original CherryTree can still open it.

![The Save As window with the storage types](images/save-as.png)

## Why a copy is needed

The original CherryTree does not support rich tables, drawing canvases or password-protected areas. If it opens and saves a document that has them, they can be lost.

The different file endings help you see which program a document belongs to.

## File formats

| Storage type | CherryTree DocModel | Original CherryTree |
|:--|:--|:--|
| SQLite file | `.ctbx` | `.ctb` |
| SQLite file, encrypted | `.ctxx` | `.ctx` |
| XML file | `.ctdx` | `.ctd` |
| XML file, encrypted | `.ctzx` | `.ctz` |
| Multiple files in folders | a folder | a folder |

**SQLite (`.ctbx`) is a good choice for most people.** It suits large documents with many images, and it is the format that supports [password-protected areas](password-protection.md).

The encrypted formats protect the whole document with one password. While such a document is open, the program works on an unencrypted copy in a temporary folder. The copy is deleted when you close the document, but it stays there if the program or the computer crashes.

{: .note }
A multiple-file document is a folder in both programs, so its name does not show which program it belongs to. Save it to a new folder.
