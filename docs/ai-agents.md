---
title: AI agents
nav_order: 9
---

# AI agents

An AI agent, such as Claude Code, can read and edit the document that is open in CherryTree DocModel while you watch. This is off until you turn it on. On Windows it needs Windows 10 version 1803 or later.

You can ask an agent to:

- find notes about a topic, even when they use other words;
- sort, move and group nodes;
- make a new page from your notes, a web page or a document;
- tidy a page: headings, tables, code boxes and colours;
- summarise a page or a whole branch;
- draw a simple diagram.

In this video, Claude Code runs in the terminal inside the window. It creates a node and adds a formatted table:

<video src="images/agent-demo.mp4" controls muted playsinline width="100%">
  <a href="images/agent-demo.mp4">Watch the video</a>
</video>

{: .note }
What the agent reads is sent to the company that runs its AI model. Check its privacy terms first, and hide the notes you want to keep out of reach.

## Turn it on

1. Choose **Tools > Allow/Deny AI Agent Access**.
2. A window shows how to connect each agent, with a **Copy** button. Do this once for each agent you use.

| Agent | How to connect it |
|:--|:--|
| Claude Code | Run the command in a terminal. It starts with `claude mcp add cherrytree` |
| Codex CLI | Run the command in a terminal. It starts with `codex mcp add cherrytree` |
| Gemini CLI | Add the text to `~/.gemini/settings.json`, under `mcpServers` |
| GitHub Copilot | Add the text to `~/.copilot/mcp-config.json`, under `mcpServers` |

Other agents that support MCP (Model Context Protocol) can use the same command.

Then start the agent and ask for something, for example: *"In CherryTree, make a page that summarises the Projects branch."*

The program remembers the setting. Choose the same menu item to turn access off.

## What an agent can do

An agent can list, read and search nodes; add, move, change and delete them; edit and format text; and work with tables, code boxes, images, formulas, attached files and drawings.

It cannot run code, export, save, change your preferences or unlock protected areas through CherryTree DocModel. An agent can have other tools of its own that do such things.

## Stay in control

**Undo.** Each change is one undo step with a name that starts with "Agent:". Press `Ctrl+Z` to undo it. If the [timeline](undo-and-timeline.md#timeline) is on, the changes are listed there too.

**Questions before deleting.** The program asks you before an agent deletes nodes, objects, drawings, table rows or columns, or a large amount of text. The window shows what would be lost.

![The question shown when an agent wants to delete a node](images/agent-delete.png)

**Allow Deletions for 10 Minutes** stops the questions for that time. To turn them off completely, untick **Ask Before AI Agents Delete** in **Preferences > Miscellaneous**.

**Hidden nodes.** To hide a node from agents, open its properties (`F2`) and tick **This Node** or **The Subnodes** beside **Hide from AI Agents**.

![Node properties, with Hide from AI Agents near the bottom](images/node-properties.png)

**Nodes an agent cannot change.** Read-only nodes, shared nodes and locked [password-protected areas](password-protection.md) are refused.

**Backup.** Before the first change by an agent in a session, the program copies the saved document to a file ending in `.agent-backup`, next to its backups.

**Only on your computer.** The agent connects through a local socket that only your user account can use. It is not open to the network.
