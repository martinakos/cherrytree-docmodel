Changes since previous release:

### Windows installer

This is the first release with a Windows version: `cherrytree-docmodel_1.7.4.24_win64_setup.exe`. LaTeX, OCR and AI agent access are included (AI agent access needs Windows 10 version 1803 or later).

- It installs next to the original CherryTree, with its own name, settings and file types, so you can keep both
- The installer is not signed, so Windows may show a warning before it runs: choose **More info**, then **Run anyway**
- It is tested automatically on Windows, but few people have used it so far. Please [report any problem](https://github.com/martinakos/cherrytree-docmodel/issues)

### Settings in their own folder

DocModel now keeps its settings in a `cherrytree-docmodel` folder. It used to share the folder of the original CherryTree, which deletes the settings it does not know when it saves. The first start copies your existing settings.

### Protected areas

- The timeline file is not encrypted, and it stored the text typed in an unlocked area and the names of its nodes. What is done in an area is now listed only as "Protected" or "Visited". Entries already in a timeline file are replaced when you open a document with protected areas
- Removing the protection or changing the password of an unlocked area accepted any text as the current password
- Text deleted from a SQLite document is now overwritten in the file on every system
- The icon of an area stayed as unlocked after locking it

### Fixes
- Formatting text in a cell of a plain table or in a CodeBox changed the text of the node next to it. Now a message says that a Rich Table is needed
- Text typed right before bold text (or any other format) became bold after undo and redo
- With the word count on, one undo removed several words
- **Collapse All Nodes** never ran, because it had the same shortcut as **Lock Protected Areas**. It is now Ctrl+Shift+Y
- An ellipse drawn after a text in a canvas had a line joining it to the text
- A crash when a window was closed soon after opening a document
- When LaTeX rejects a formula, the console shows the reason

### Help
- **Online Manual** (F1) opens the new [DocModel help site](https://martinakos.github.io/cherrytree-docmodel/)
- **Check Newer Version** compares with the latest DocModel release

### Tests
- All the tests also run on Windows, including OCR and AI agent access
- The installer is checked together with the installer of the original CherryTree
