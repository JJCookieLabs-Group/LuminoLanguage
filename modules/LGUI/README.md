# LGUI 2.0.0 — CSS preview (unreleased)

Development branch based on Lumino 2.4.56 (C++17). The Win32 backend retains the existing controls and function signatures, with CSS styling and responsive layout added. There is no Chromium, WebView, Electron or editor-specific widget.

## Build and try (Windows x64, matching MSYS2 UCRT64 compiler and Boost)

From the repository root in UCRT64:

```sh
g++ -std=c++17 -O2 -shared -I. modules/LGUI/LGUI.cpp -o modules/LGUI/LGUI.dll -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lws2_32 -lmswsock
g++ -std=c++17 -O0 -I modules/LGUI modules/LGUI/test_css.cpp -o css_test.exe
./css_test.exe
cd modules/LGUI
lpm build
lpm install ./LGUI-2.0.0-windows-x64.lmpkg
lumino test.lmno
lumino test_css.lmno
cd examples/css
lumino main.lmno
```

Use the **matching** 2.4.56 engine/toolchain; installing this preview locally replaces LGUI in that LPM home. For isolated tests set LUMINO_HOME to a fresh directory first. To restore the stable package use lpm install LGUI@1.2.0. Do not publish the preview until Windows integration and DPI checks pass.

CMake targets: LGUI (Windows only), lgui_css_test (portable).

## New API

| Function | Description |
|---|---|
| loadCSS(path) | Read a UTF-8 CSS file relative to the working directory. Replaces stylesheet. |
| setCSS(text) | Parse and replace CSS from a string; may run before window(). |
| clearCSS() | Remove custom rules and recompute layout. |
| setId(handle,id) | Unique case-sensitive CSS ID; empty string clears. |
| addClass(handle,name), removeClass(handle,name) | Add/remove a CSS class. |
| getComputedStyle(handle) | Dictionary of matching declarations and inherited text properties. |
| getBounds(handle) | (x,y,width,height) relative to client area, in logical pixels. |
| getDPI() | Current window DPI. |
| getWindowSize() | Client width and height in logical pixels. |
| getScreenSize() | Current monitor work-area size in logical pixels. |
| maximize(), restore() | Maximize or restore window. |
| onResize(callback[,params]) | Bind resize callback; VOID unbinds. Resize event uses ID 0. |

All existing controls, callback semantics, file dialogs, timers and handles remain available. Coordinates now use 96-DPI logical pixels, scaled for the current monitor. Windows 10/11 per-monitor v2 thread context is requested dynamically, with fallback on unsupported systems. Test actual multi-monitor behavior before release.

## CSS subset

- Selectors: universal *, control type, #id, .class, simple compound selectors, comma groups; specificity and source order.
- Pseudo-classes: hover, active (buttons), focus, disabled, checked (checkbox/radio). Dynamic state rules affect colors and button paint; font and geometry use the base state.
- Window background, inherited font-family (single family), font-size (logical px), font-weight, color.
- Native label/input/textarea text and background colors, with OS-dependent behavior for other standard controls.
- Owner-drawn buttons: colors, border-radius, border-width, border-color, border shorthand (solid/none), horizontal padding, text-align.
- Root-level flex row/column with padding (single value), gap, align-items center/stretch. No nested flex, flex-grow, wrap or justify-content yet.
- width/height, min/max width/height, left/top/right/bottom, position:absolute, px and percentage lengths. Absolute position remains default; CSS overrides the stored legacy geometry. Opposite-edge anchors resize on WM_SIZE.
- Comments and quoted values. Invalid selector syntax/declarations are rejected. Unsupported properties are ignored by rendering; they may still appear in getComputedStyle.

Example: see examples/css/main.lmno and style.css. The first CSS renderer uses native Win32 controls and GDI owner-drawn buttons with ClearType fonts. It is not Direct2D/DirectWrite yet and is not a full browser CSS implementation.

Not yet implemented: nested containers/panel API, images/canvas/table/tree/menu/tabs, shadows, gradients, opacity, animations, transitions, full flexbox, accessibility audit, macOS/Linux backend. No custom code editor component is planned as a dependency.

## Validation status

Source preview only. Portable parser tests and native GUI integration test included. Do not claim successful Windows execution or publish to the online registry before actual validation.

---

## LGUI 1.x API reference (historical)

# LGUI 1.1.0 — Lumino Graphical User Interface

Native Windows x64 module, C++17 and Win32. Requires matching Lumino 2.3-dev3/LPM 0.2 ABI. No Python or browser at runtime.

Install: `lpm install LGUI` (or `lpm update LGUI` for existing installations). Local build: use the same MSYS2 UCRT64 GCC/Boost as the engine:
```sh
g++ -std=c++17 -O2 -shared -I. modules/LGUI/LGUI.cpp -o LGUI.dll -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lws2_32 -lmswsock
```
Copy the DLL and package.json into one directory and run `lpm build`. Keep the engine's GCC runtime DLLs next to lumino.exe.

```lmno
addm //lumlan// as //ll//
addm //LGUI// as //gui//
ll.init()
gui.init()

gui.window("LGUI - Counter",480,250)
var count:(int)=0
var title:(int)=gui.label("Count: 0",20,20,260,32)
var button:(int)=gui.button("Increment",20,65,160,36)
var quit:(int)=gui.button("Close",20,120,160,36)

ll.defin("increment",(step:(int)),return:(VOID)):{
    count+=step
    gui.setText(title,"\f{count}")
}
ll.defin("quitApp",(),return:(VOID)):{
    gui.close()
}
gui.onClick(button,increment,(1,))
gui.onClick(quit,quitApp,())
gui.mainloop()
```

All parameters are positional. Controls return integer handles. The window uses client-area pixel coordinates, not automatic layout. Only one window per module instance. Each control accepts (content,x,y[,width,height]); dropdown content is a list of strings; slider/progressbar content is an integer 0..100. Default sizes: 180x28, label 240x28, textarea 180x100, dropdown 180x180 (drop-down height).

| Function | Description |
|---|---|
| window(title,width,height) | Create and show a window |
| label/button/input/textarea/checkbox/radio(content,x,y[,w,h]) | Native controls |
| dropdown(items,x,y[,w,h]) | Choice control |
| slider/progressbar(value,x,y[,w,h]) | Numeric controls (0–100) |
| getText(id), setText(id,text) | Read/change label or edit text |
| getChecked(id), setChecked(id,bool) | Checkbox/radio state |
| getIndex(id), setIndex(id,index) | Dropdown zero-based selection; -1 clears |
| getValue(id), setValue(id,value) | Slider/progress value |
| move(id,x,y,w,h), setVisible(id,bool), setEnabled(id,bool) | Control layout and visibility |
| on(id,callback[,params]), onClick(id,callback[,params]) | Bind a Lumino function reference with optional tuple arguments, or VOID to unbind |
| click(id) | Programmatically trigger a clickable widget |
| timer(ms[,callback[,params]]), stopTimer(id) | Repeating Win32 timer; ms >= 10 |
| nextEvent() | Pop an event dictionary with id/type, or VOID |
| poll() | Process messages without blocking; returns whether window is open |
| mainloop() | Process messages until window closes |
| isOpen(), close(), show(), hide(), setTitle(title) | Window lifecycle |
| alert(message[,title]), confirm(message[,title]) | Modal dialogs; confirm returns bool |
| filedialog([title]), colordialog() | Open file or choose color; VOID on cancel |

Callbacks run synchronously on the interpreter thread after Win32 message dispatch. Do not call mainloop/poll recursively from callbacks. Pass a callback as a function reference, not function("increment",()). Optional params must be a tuple: (), (value,), or (x,y). Omitting params preserves the 1.0.0 zero-argument behavior. Arguments are evaluated at registration and stored as Lumino values (mutable values retain their identity). The callback and arguments are copied before invocation, so it may unbind itself or close the window safely. Change events come from native notifications; setting a selection/slider programmatically does not guarantee a change event. A bounded event queue retains the last 1024 events. Handles become invalid on close; use new handles for a reopened window.

Limitations: no named arguments, custom painting/canvas, images, menus, advanced layout, multiwindow management, accessibility audit, macOS/Linux, or browser support in 1.1.0. Radio buttons use the native window's default group; explicit groups are planned. Dialogs require an interactive Windows desktop. Do not use GUI callbacks for long blocking work. Native code is not sandboxed.
