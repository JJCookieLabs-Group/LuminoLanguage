> Historical module documentation retained for reference. On Lumino 2.5.12, a native package must match the engine ABI `lumino-private-7-clvs-compact-int-cxx23` and the target compiler/platform. An older package version may require rebuilding or may not be compatible.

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
