---
title: Home
nav_order: 1
---

# CherryTree DocModel

CherryTree DocModel is a note-taking application. Your notes are pages in a tree, and a page can hold formatted text, images, tables, code and drawings.

It is a fork of [CherryTree](https://github.com/giuspen/cherrytree) by Giuseppe Penone and Evgenii Gurianov. This help covers what the fork adds or changes, plus a [short introduction](basics.md) for new users.

![The main window, with the tree on the left and a page with a rich table on the right](images/main-window.png)

## Install

Download the file for your system from the [releases page](https://github.com/martinakos/cherrytree-docmodel/releases).

### Debian and Ubuntu

There is a `.deb` package for Debian 12 and for Ubuntu 22.04, 24.04, 25.04 and 26.04, for 64-bit Intel and AMD computers. Open a terminal in the download folder and run this command, with the name of the file you downloaded:

```sh
sudo apt install ./cherrytree-docmodel_VERSION_amd64.deb
```

### Other Linux distributions

Use the AppImage. Make it executable, then start it:

```sh
chmod +x CherryTree-DocModel-*.AppImage
./CherryTree-DocModel-*.AppImage
```

### Windows

Download the installer, `cherrytree-docmodel_VERSION_win64_setup.exe`, and run it. It is for 64-bit Windows.

The installer is not signed, so Windows may show a warning before it runs. Choose **More info**, then **Run anyway**.

### macOS

Download `CherryTree-DocModel-VERSION-macos-arm64.dmg`, open it and drag **CherryTree DocModel** to the **Applications** folder. It needs macOS 15 or later and a Mac with an Apple processor (M1 or later).

The app is not signed with an Apple developer account, so macOS blocks it the first time:

1. Open the app, and close the message that says it was not opened.
2. Open **System Settings > Privacy & Security** and scroll down to the message about CherryTree DocModel.
3. Choose **Open Anyway** and confirm with your password.

To write LaTeX formulas, install [MacTeX](https://www.tug.org/mactex/) as well.

## Using it next to the original CherryTree

CherryTree DocModel is a separate program called `cherrytree-docmodel`, with a purple icon, so both can be installed on the same computer.

{: .warning }
If you already have CherryTree notes, read [Opening existing notes](existing-notes.md) before you edit them. Changes are saved to the file you opened, automatically, every 10 minutes.

## What the fork adds

| Feature | What it does |
|:--|:--|
| [Rich tables](rich-tables.md) | Formatted text, images, links, lists and formulas inside table cells |
| [Drawing canvases](drawing-canvases.md) | Shapes, arrows, curves and text drawn over a page |
| [Undo, redo and the timeline](undo-and-timeline.md) | Undo for text, objects, drawings and tree changes, and a history you can replay |
| [Text in images](text-in-images.md) | Search finds words inside screenshots and photos |
| [Password-protected areas](password-protection.md) | Encrypt one part of the tree |
| [AI agents](ai-agents.md) | An agent such as Claude Code can read and edit your notes, if you allow it |
| [Export, menus and toolbars](export-and-interface.md) | PDF and HTML export that match the editor, and menus you can change |

## Report a problem

Open an issue on the [issues page](https://github.com/martinakos/cherrytree-docmodel/issues) of the fork.
