# ezDesktop

The launcher of an app on a freedesktop desktop (linux), in one header : `include/ezlibs/ezDesktop.hpp`, namespace
`ez::desktop`, C++11.

A window gives the desktop its name only (the app id of wayland, the `WM_CLASS` of x11). The desktop finds the icon of
the app in the `.desktop` file of that name, while the app is open and on its pin once it is closed. The app puts its
launcher and its icon in the folder of the user before its first window : the desktop reads them once.

- `Entry` : its id (the name of its windows and of its files : letters, digits, `.`, `_`, `-`), its name, its comment,
  its categories, the svg text of its icon, whether it prefers the discrete gpu of a laptop.
- `getPlacesOfEnvironment()` : the folder of the user (`XDG_DATA_HOME`, else `~/.local/share`) and those of the system
  (`XDG_DATA_DIRS`, else `/usr/local/share` and `/usr/share`).
- `install(entry, program, places)` : `applications/<id>.desktop` and `icons/hicolor/scalable/apps/<id>.svg` in the
  folder of the user, the launcher naming the program quoted and the icon by its path ; written only when they change
  (the desktop watches the folder). A launcher of that id installed for everyone hides it : the one the app made is
  removed, one the user wrote stays. What a launcher cannot say (a quote, a dollar, a percent, a backslash, a control
  character) is refused, nothing written. Empty : done ; else what failed. Out of linux, it does nothing.
- `getCurrentProgram()` : the program running, by its full path (`/proc/self/exe`).
- `getEntryText(entry, program, iconPath)` : the text of the launcher.

```cpp
#include <ezlibs/ezDesktop.hpp>

ez::desktop::Entry entry;
entry.id = "nabla";  // the app id its window gives
entry.name = "nabla";
entry.categories = "Graphics;Development;";
entry.iconSvg = svgText;
const auto error = ez::desktop::install(entry, ez::desktop::getCurrentProgram(), ez::desktop::getPlacesOfEnvironment());
```
