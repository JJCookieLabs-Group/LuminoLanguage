# Lumino 2.4.51 — static playground

Open [index.html](index.html) locally in a browser, or publish this folder with GitHub Pages.

The playground is a **static code editor**, not an interpreter. It includes a small example gallery, editable source, copy, reset and `.lmno` download. No JavaScript implementation of the Lumino language is used, and the buttons **do not execute** Lumino programs.

## Run the result with the actual engine

1. Choose an example or type Lumino source.
2. Click **Download .lmno** (or copy the code into VS Code).
3. From an environment with Lumino installed, run `lumino file.lmno`.
4. To check syntax without running, use `lumino check file.lmno`.

The examples target the `native-2.4.51-lvm` branch. Some examples demonstrate `rescon` monitoring; the module cannot impose resource limits. The browser does not have permission to launch arbitrary local EXEs. Creating an actually executable web playground would require a separately designed, isolated back end or a genuine WebAssembly port with safeguards.

To publish on GitHub Pages, configure Pages to serve an appropriate branch/folder or copy this static folder into your Pages site. Merely committing this folder does **not** enable Pages.
